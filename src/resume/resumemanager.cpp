/*
 * Strawberry Music Player
 * Copyright 2026, Strawberrytag contributors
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

#include "resumemanager.h"

#include <algorithm>

#include <QCoreApplication>
#include <QDateTime>
#include <QRegularExpression>
#include <QTimer>

#include "constants/timeconstants.h"
#include "core/logging.h"
#include "core/player.h"
#include "core/settings.h"
#include "playlist/playlist.h"
#include "playlist/playlistitem.h"
#include "playlist/playlistmanager.h"
#include "resumestore.h"
#include "workkey.h"

using namespace Qt::Literals::StringLiterals;

namespace {

constexpr char kSettingsGroup[] = "Hoerpositionen";
constexpr char kEnabled[] = "enabled";
constexpr char kGenres[] = "genres";
constexpr char kDeviceId[] = "device_id";

// A new resume position is only made after listening longer than this, sampling a work leaves nothing behind.
constexpr qint64 kMinListenedMsec = 2LL * 60 * 1000;
// Positions this close to the start aren't worth continuing at.
constexpr qint64 kMinResumeMsec = 5000;
// A track counts as played to the end in the last 30 seconds, or after 97 percent.
constexpr qint64 kNearEndMsec = 30000;
constexpr double kNearEndRatio = 0.97;
constexpr int kTickMsec = 1000;
// Regular saves while playing, every 15 seconds.
constexpr int kTicksPerSave = 15;
// Looking for the saved chapter while the tags of the playlist are loading, for up to 10 seconds.
constexpr int kPendingJumpTries = 20;
constexpr int kPendingJumpIntervalMsec = 500;

}  // namespace

ResumeManager::ResumeManager(const SharedPtr<Player> player, const SharedPtr<PlaylistManager> playlist_manager, const SharedPtr<ResumeStore> store, QObject *parent)
    : QObject(parent),
      player_(player),
      playlist_manager_(playlist_manager),
      store_(store),
      tick_timer_(new QTimer(this)),
      enabled_(true),
      ticks_since_save_(0) {

  setObjectName(QLatin1String(metaObject()->className()));

  tick_timer_->setInterval(kTickMsec);
  QObject::connect(tick_timer_, &QTimer::timeout, this, &ResumeManager::Tick);

}

ResumeManager::~ResumeManager() {
  if (player_) player_->SetPlayOffsetHook(nullptr);
}

void ResumeManager::Init() {

  ReloadSettings();

  // The device id stays on this device, the settings group isn't exported or synced.
  {
    Settings s;
    s.beginGroup(kSettingsGroup);
    QString device_id = s.value(kDeviceId).toString();
    static const QRegularExpression valid_id(u"^[0-9a-f]{32}$"_s);
    if (!valid_id.match(device_id).hasMatch()) {
      device_id = ResumeStore::NewDeviceId();
      s.setValue(kDeviceId, device_id);
    }
    s.endGroup();
    store_->SetDeviceId(device_id);
  }

  store_->Load();

  player_->SetPlayOffsetHook([this](const Song &song, const int row, const quint64 offset_nanosec, const EngineBase::TrackChangeFlags change) {
    return TrackStarting(song, row, offset_nanosec, change);
  });

  QObject::connect(&*player_, &Player::Playing, this, &ResumeManager::Playing);
  QObject::connect(&*player_, &Player::Resumed, this, &ResumeManager::Playing);
  QObject::connect(&*player_, &Player::Paused, this, &ResumeManager::PausedOrStopped);
  QObject::connect(&*player_, &Player::Stopped, this, [this]() {
    tick_timer_->stop();
    LeaveCurrent(QString());
  });
  QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, &ResumeManager::SaveNow);

}

void ResumeManager::ReloadSettings() {

  Settings s;
  s.beginGroup(kSettingsGroup);
  enabled_ = s.value(kEnabled, true).toBool();
  genres_ = s.value(kGenres, WorkKey::DefaultGenres()).toStringList();
  s.endGroup();

}

qint64 ResumeManager::RewindMsec(const qint64 paused_msec) {

  if (paused_msec < 60LL * 1000) return 3000;
  if (paused_msec < 60LL * 60 * 1000) return 10000;
  return 30000;

}

quint64 ResumeManager::TrackStarting(const Song &song, const int row, const quint64 offset_nanosec, const EngineBase::TrackChangeFlags change) {

  if (!enabled_) return offset_nanosec;

  const QString kind = WorkKey::DetectKind(song, genres_);
  const QString work = kind.isEmpty() ? QString() : WorkKey::ForSong(song, kind);

  if (current_.is_valid() && current_.work != work) {
    LeaveCurrent(work);
  }

  if (work.isEmpty()) {
    current_ = Current();
    return offset_nanosec;
  }

  const bool entering = current_.work != work;
  if (entering) current_ = Current();
  pending_jump_ = PendingJump();
  current_.work = work;
  current_.kind = kind;
  current_.track = WorkKey::SongKey(song);
  current_.row = row;
  current_.pos_ms = static_cast<qint64>(offset_nanosec / kNsecPerMsec);
  current_.dur_ms = song.length_nanosec() > 0 ? song.length_nanosec() / kNsecPerMsec : 0;
  ticks_since_save_ = 0;

  const ResumeRecord record = store_->Get(work);
  const qint64 now_ms = QDateTime::currentMSecsSinceEpoch();

  if (!entering) {
    // The next chapter of the same work.
    if (record.is_valid() && record.is_in_progress()) SaveCurrent(false);
    return offset_nanosec;
  }

  // Strawberry's own resume at startup, or a deliberate start position, wins.
  if (offset_nanosec != 0) return offset_nanosec;
  if (!record.is_valid() || record.IsExpired(now_ms)) return offset_nanosec;

  const qint64 resume_ms = std::max(0LL, record.pos_ms - RewindMsec(now_ms - ResumeRecord::ClockMilliseconds(record.t)));

  if (record.track == current_.track) {
    if (resume_ms < kMinResumeMsec) return offset_nanosec;
    qLog(Debug) << "Continuing" << work << "at" << resume_ms << "ms";
    current_.pos_ms = resume_ms;
    // The work was listened to before, continuing it saves right away.
    current_.listened_ms = kMinListenedMsec;
    return static_cast<quint64>(resume_ms) * kNsecPerMsec;
  }

  // Playing the album or folder from its start continues at the saved chapter, picking a chapter plays that chapter.
  if (change & EngineBase::TrackChangeType::Auto) return offset_nanosec;
  Playlist *playlist = playlist_manager_->active();
  if (!playlist || !IsFirstRowOfWork(playlist, work, row)) return offset_nanosec;

  // The tags of the other files of a playlist can still be loading, so the saved chapter is looked for again for a few seconds.
  // Until then the position isn't saved, so the start of the first chapter doesn't replace it.
  pending_jump_.work = work;
  pending_jump_.track = record.track;
  pending_jump_.row = row;
  pending_jump_.resume_ms = resume_ms;
  pending_jump_.tries = 0;
  QTimer::singleShot(0, this, &ResumeManager::TryPendingJump);
  return offset_nanosec;

}

void ResumeManager::TryPendingJump() {

  if (!pending_jump_.is_valid()) return;
  // The user went on with something else meanwhile.
  if (current_.work != pending_jump_.work || current_.row != pending_jump_.row) {
    pending_jump_ = PendingJump();
    return;
  }

  Playlist *playlist = playlist_manager_->active();
  const int resume_row = playlist ? RowOfTrack(playlist, pending_jump_.work, pending_jump_.track) : -1;
  if (resume_row >= 0 && resume_row != pending_jump_.row) {
    const qint64 resume_ms = pending_jump_.resume_ms;
    qLog(Debug) << "Continuing" << pending_jump_.work << "at row" << resume_row << "at" << resume_ms << "ms";
    pending_jump_ = PendingJump();
    current_.listened_ms = kMinListenedMsec;
    player_->PlayAt(resume_row, false, static_cast<quint64>(resume_ms) * kNsecPerMsec, EngineBase::TrackChangeType::Manual, Playlist::AutoScroll::Maybe, false);
    return;
  }

  if (++pending_jump_.tries >= kPendingJumpTries) {
    qLog(Debug) << "Saved chapter of" << pending_jump_.work << "is not in the playlist";
    pending_jump_ = PendingJump();
    return;
  }
  QTimer::singleShot(kPendingJumpIntervalMsec, this, &ResumeManager::TryPendingJump);

}

void ResumeManager::Tick() {

  if (!current_.is_valid()) return;

  const SharedPtr<EngineBase> engine = player_->engine();
  if (engine) {
    const qint64 position_ns = engine->position_nanosec();
    const qint64 length_ns = engine->length_nanosec();
    if (position_ns >= 0) current_.pos_ms = position_ns / kNsecPerMsec;
    if (length_ns > 0) current_.dur_ms = length_ns / kNsecPerMsec;
  }
  current_.listened_ms += kTickMsec;

  if (++ticks_since_save_ >= kTicksPerSave) {
    ticks_since_save_ = 0;
    SaveCurrent(false);
  }

}

void ResumeManager::Playing() {
  if (current_.is_valid()) tick_timer_->start();
}

void ResumeManager::PausedOrStopped() {

  tick_timer_->stop();
  if (current_.is_valid()) SaveCurrent(true);

}

void ResumeManager::SaveNow() {

  if (current_.is_valid()) SaveCurrent(true);
  store_->Flush();

}

void ResumeManager::SaveCurrent(const bool commit) {

  if (!current_.is_valid() || pending_jump_.is_valid()) return;

  const ResumeRecord existing = store_->Get(current_.work);
  const bool has_record = existing.is_valid() && existing.is_in_progress();
  if (!has_record && current_.listened_ms < kMinListenedMsec) return;

  ResumeRecord record;
  record.work = current_.work;
  record.kind = current_.kind;
  record.track = current_.track;
  record.pos_ms = current_.pos_ms;
  record.track_dur_ms = current_.dur_ms;
  record.speed = existing.is_valid() ? existing.speed : 1.0;
  record.pinned = existing.is_valid() && existing.pinned;
  record.state = QLatin1String(ResumeRecord::kStateInProgress);

  // Nothing changed since the last save, a pause right after a save doesn't need a new clock value.
  if (has_record && existing.track == record.track && existing.pos_ms == record.pos_ms && !commit) return;

  store_->SetLocal(record, commit);

}

bool ResumeManager::NearEnd() const {

  if (current_.dur_ms <= 0) return false;
  return current_.dur_ms - current_.pos_ms <= kNearEndMsec || static_cast<double>(current_.pos_ms) >= kNearEndRatio * static_cast<double>(current_.dur_ms);

}

void ResumeManager::LeaveCurrent(const QString &next_work) {

  if (!current_.is_valid()) return;

  if (NearEnd() && next_work != current_.work) {
    Playlist *playlist = playlist_manager_->active();
    int next_row = -1;
    if (playlist) {
      for (int i = current_.row + 1; i < playlist->rowCount(); ++i) {
        const Song song = playlist->item_at(i)->EffectiveMetadata();
        const QString kind = WorkKey::DetectKind(song, genres_);
        if (!kind.isEmpty() && WorkKey::ForSong(song, kind) == current_.work) {
          next_row = i;
          break;
        }
      }
    }
    const ResumeRecord existing = store_->Get(current_.work);
    if (next_row >= 0) {
      // A chapter ended and the playlist went on with something else, continue with the next chapter of the work.
      current_.track = WorkKey::SongKey(playlist->item_at(next_row)->EffectiveMetadata());
      current_.pos_ms = 0;
      current_.dur_ms = 0;
      SaveCurrent(true);
    }
    else if ((existing.is_valid() && existing.is_in_progress()) || current_.listened_ms >= kMinListenedMsec) {
      ResumeRecord record = existing;
      record.work = current_.work;
      record.kind = current_.kind;
      record.track = current_.track;
      record.pos_ms = current_.pos_ms;
      record.track_dur_ms = current_.dur_ms;
      if (!existing.is_valid()) record.speed = 1.0;
      record.state = QLatin1String(ResumeRecord::kStateFinished);
      qLog(Debug) << "Finished" << current_.work;
      store_->SetLocal(record, true);
    }
  }
  else {
    SaveCurrent(true);
  }

  current_ = Current();

}

int ResumeManager::RowOfTrack(Playlist *playlist, const QString &work, const QString &track) const {

  for (int i = 0; i < playlist->rowCount(); ++i) {
    const Song song = playlist->item_at(i)->EffectiveMetadata();
    if (WorkKey::SongKey(song) != track) continue;
    const QString kind = WorkKey::DetectKind(song, genres_);
    if (!kind.isEmpty() && WorkKey::ForSong(song, kind) == work) return i;
  }
  return -1;

}

bool ResumeManager::IsFirstRowOfWork(Playlist *playlist, const QString &work, const int row) const {

  for (int i = 0; i < row && i < playlist->rowCount(); ++i) {
    const Song song = playlist->item_at(i)->EffectiveMetadata();
    const QString kind = WorkKey::DetectKind(song, genres_);
    if (!kind.isEmpty() && WorkKey::ForSong(song, kind) == work) return false;
  }
  return true;

}
