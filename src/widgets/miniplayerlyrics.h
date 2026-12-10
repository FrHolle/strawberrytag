/*
 * Strawberry Music Player
 * Copyright 2026, Strawberrytag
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

#ifndef MINIPLAYERLYRICS_H
#define MINIPLAYERLYRICS_H

#include "config.h"

#include <QWidget>
#include <QList>
#include <QString>
#include <QStringList>

#include "utilities/lrcutils.h"

class QPaintEvent;

// Shows the lyrics of the playing song in the mini player, the current line in the middle.
// Synchronized lyrics follow their timestamps, plain lyrics scroll along with the position in the song.
// The background is at least half opaque, so the text stays readable on a see-through mini player.
class MiniPlayerLyrics : public QWidget {
  Q_OBJECT

 public:
  explicit MiniPlayerLyrics(QWidget *parent = nullptr);

  void SetLyrics(const QString &lyrics, const Utilities::LRCLines &synced_lyrics_lines, const qint64 offset_msec);
  void SetPosition(const qint64 position_msec, const qint64 length_msec);
  void SetBackgroundOpacity(const int opacity);

  bool synced() const { return !times_.isEmpty(); }

 protected:
  void paintEvent(QPaintEvent *e) override;

 private:
  QStringList lines_;
  QList<qint64> times_;  // Only for synchronized lyrics, the start of each line in milliseconds.
  qint64 offset_msec_;
  qsizetype current_line_;
  int background_opacity_;
};

#endif  // MINIPLAYERLYRICS_H
