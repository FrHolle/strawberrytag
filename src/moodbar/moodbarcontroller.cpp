/*
 * Strawberry Music Player
 * This file was part of Clementine.
 * Copyright 2012, David Sansome <me@davidsansome.com>
 * Copyright 2019-2026, Jonas Kvinge <jonas@jkvinge.net>
 *
 * Strawberry is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Strawberry is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Strawberry.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include <QObject>
#include <QByteArray>
#include <QUrl>

#include "includes/shared_ptr.h"
#include "core/song.h"
#include "core/settings.h"
#include "core/player.h"
#include "engine/enginebase.h"
#include "constants/seekbarsettings.h"
#include "constants/moodbarsettings.h"

#include "moodbarcontroller.h"
#include "moodbarloader.h"
#include "moodbarpipeline.h"


MoodbarController::MoodbarController(const SharedPtr<Player> player, const SharedPtr<MoodbarLoader> moodbar_loader, QObject *parent)
    : QObject(parent),
      player_(player),
      moodbar_loader_(moodbar_loader),
      seekbar_enabled_(false),
      analyzer_enabled_(false) {

  ReloadSettings();

}

void MoodbarController::ReloadSettings() {

  Settings s;
  s.beginGroup(SeekbarSettings::kSettingsGroup);
  const bool seekbar = static_cast<SeekbarSettings::Mode>(s.value(QLatin1String(SeekbarSettings::kMode), static_cast<int>(SeekbarSettings::kDefaultMode)).toInt()) == SeekbarSettings::Mode::Moodbar;
  s.endGroup();

  s.beginGroup(MoodbarSettings::kAnalyzerSettingsGroup);
  const bool analyzer = s.value(MoodbarSettings::kAnalyzerColors, MoodbarSettings::kDefaultAnalyzerColors).toBool();
  s.endGroup();

  const bool was_seekbar = seekbar_enabled_;
  const bool was_analyzer = analyzer_enabled_;
  seekbar_enabled_ = seekbar;
  analyzer_enabled_ = analyzer;

  ApplyEnabledTransition(was_seekbar, was_analyzer);

}

void MoodbarController::SetEnabled(const bool enabled) {

  if (enabled == seekbar_enabled_) return;

  const bool was_seekbar = seekbar_enabled_;
  seekbar_enabled_ = enabled;

  ApplyEnabledTransition(was_seekbar, analyzer_enabled_);

}

void MoodbarController::SetAnalyzerEnabled(const bool enabled) {

  if (enabled == analyzer_enabled_) return;

  const bool was_analyzer = analyzer_enabled_;
  analyzer_enabled_ = enabled;

  ApplyEnabledTransition(seekbar_enabled_, was_analyzer);

}

void MoodbarController::ApplyEnabledTransition(const bool was_seekbar, const bool was_analyzer) {

  const bool newly_enabled = (seekbar_enabled_ && !was_seekbar) || (analyzer_enabled_ && !was_analyzer);

  // Enabling mid-track: generate for whatever song is currently playing.
  // The loader caches the result, so a consumer that is already running just gets the same data again.
  if (newly_enabled && !current_song_.url().isEmpty()) {
    GenerateMoodbar(current_song_);
  }

  // Disabling reverts the seekbar to a normal slider and the analyzer to its normal colors.
  if (!seekbar_enabled_ && was_seekbar) Q_EMIT CurrentMoodbarDataChanged();
  if (!analyzer_enabled_ && was_analyzer) Q_EMIT AnalyzerMoodbarDataChanged();

}

void MoodbarController::EmitData(const QByteArray &data) {

  if (seekbar_enabled_) Q_EMIT CurrentMoodbarDataChanged(data);
  if (analyzer_enabled_) Q_EMIT AnalyzerMoodbarDataChanged(data);

}

void MoodbarController::CurrentSongChanged(const Song &song) {

  // Track the playing song even while disabled so enabling mid-track can generate the moodbar for it without waiting for the next song change.
  current_song_ = song;

  if (!Active()) return;

  GenerateMoodbar(song);

}

void MoodbarController::GenerateMoodbar(const Song &song) {

  const MoodbarLoader::LoadResult load_result = moodbar_loader_->Load(song.url(), song.has_cue());
  switch (load_result.status) {
    case MoodbarLoader::LoadStatus::CannotLoad:
      EmitData(QByteArray());
      break;

    case MoodbarLoader::LoadStatus::Loaded:
      EmitData(load_result.data);
      break;

    case MoodbarLoader::LoadStatus::WillLoadAsync:
      // Emit an empty array for now so the GUI reverts to a normal progressbar.  Our slot will be called when the data is actually loaded.
      EmitData(QByteArray());

      MoodbarPipelinePtr pipeline = load_result.pipeline;
      Q_ASSERT(pipeline);
      const QUrl url = song.url();
      pipeline->NotifyFinished(this, [this, pipeline, url]() { AsyncLoadComplete(pipeline, url); });
      break;
  }

}

void MoodbarController::PlaybackStopped() {

  current_song_ = Song();

  if (Active()) {
    EmitData(QByteArray());
  }

}

void MoodbarController::AsyncLoadComplete(MoodbarPipelinePtr pipeline, const QUrl &url) {

  // If the seekbar mode or analyzer colors changed while the pipeline was in flight, suppress the emission — the seekbar should stay plain.
  if (!Active()) return;

  // Is this song still playing?
  PlaylistItemPtr current_item = player_->GetCurrentItem();
  if (!current_item || current_item->OriginalUrl() != url) {
    return;
  }
  // Did we stop the song?
  switch (player_->GetState()) {
    case EngineBase::State::Error:
    case EngineBase::State::Empty:
    case EngineBase::State::Idle:
      return;

    default:
      break;
  }

  EmitData(pipeline->data());

}
