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

#ifndef RESUMEMANAGER_H
#define RESUMEMANAGER_H

#include <QObject>
#include <QString>
#include <QStringList>

#include "includes/shared_ptr.h"
#include "core/song.h"
#include "engine/enginebase.h"
#include "resumerecord.h"

class QTimer;
class Player;
class PlaylistManager;
class Playlist;
class ResumeStore;

// Remembers the position of each spoken word work, so playing music in between doesn't lose it.
// Music is played, spoken word works are continued: see releases/KONZEPT-hoerpositionen.md, section 6.
class ResumeManager : public QObject {
  Q_OBJECT

 public:
  explicit ResumeManager(const SharedPtr<Player> player, const SharedPtr<PlaylistManager> playlist_manager, const SharedPtr<ResumeStore> store, QObject *parent = nullptr);
  ~ResumeManager() override;

  void Init();

  // Seconds rewound when continuing, by the time since the position was saved, see section 6.2.
  static qint64 RewindMsec(const qint64 paused_msec);

  // Called by Player::PlayAt() for every track that starts, returns the offset to start it at.
  quint64 TrackStarting(const Song &song, const int row, const quint64 offset_nanosec, const EngineBase::TrackChangeFlags change);

 public Q_SLOTS:
  void ReloadSettings();
  // Commits the current position and writes the file, when quitting.
  void SaveNow();

 private Q_SLOTS:
  void Tick();
  void TryPendingJump();
  void Playing();
  void PausedOrStopped();

 private:
  struct Current {
    QString work;
    QString kind;
    QString track;
    int row = -1;
    qint64 pos_ms = 0;
    qint64 dur_ms = 0;
    qint64 listened_ms = 0;
    bool is_valid() const { return !work.isEmpty(); }
  };

  struct PendingJump {
    QString work;
    QString track;
    int row = -1;
    qint64 resume_ms = 0;
    int tries = 0;
    bool is_valid() const { return !work.isEmpty(); }
  };

  // Saves the position of the current work, commit marks it as worth syncing.
  void SaveCurrent(const bool commit);
  // Leaves the current work, next_work is the work of the next track or empty for music or the end of the playlist.
  void LeaveCurrent(const QString &next_work);
  bool NearEnd() const;
  // Row of the record's track in the active playlist, -1 if it's not there.
  int RowOfTrack(Playlist *playlist, const QString &work, const QString &track) const;
  // Whether row is the first row of the work in the playlist, which is where playing an album or a folder starts.
  bool IsFirstRowOfWork(Playlist *playlist, const QString &work, const int row) const;

 private:
  SharedPtr<Player> player_;
  SharedPtr<PlaylistManager> playlist_manager_;
  SharedPtr<ResumeStore> store_;
  QTimer *tick_timer_;
  QStringList genres_;
  bool enabled_;
  Current current_;
  PendingJump pending_jump_;
  int ticks_since_save_;
};

#endif  // RESUMEMANAGER_H
