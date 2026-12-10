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

#include "config.h"

#include <QWidget>
#include <QString>
#include <QStringList>
#include <QColor>
#include <QFont>
#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QRect>
#include <QPaintEvent>

#include "miniplayerlyrics.h"

namespace {
constexpr int kPadding = 6;
constexpr int kRadius = 6;
// The background is never more see-through than this, so the text stays readable.
constexpr int kMinimumBackgroundAlpha = 200;
}  // namespace

MiniPlayerLyrics::MiniPlayerLyrics(QWidget *parent)
    : QWidget(parent),
      offset_msec_(0),
      current_line_(-1),
      background_opacity_(100) {

  setMinimumWidth(150);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

}

void MiniPlayerLyrics::SetLyrics(const QString &lyrics, const Utilities::LRCLines &synced_lyrics_lines, const qint64 offset_msec) {

  QStringList lines;
  QList<qint64> times;
  if (synced_lyrics_lines.isEmpty()) {
    lines = lyrics.trimmed().split(u'\n');
    for (QString &line : lines) line = line.trimmed();
    if (lines.count() == 1 && lines.first().isEmpty()) lines.clear();
  }
  else {
    for (const Utilities::LRCLine &line : synced_lyrics_lines) {
      lines << line.text.trimmed();
      times << static_cast<qint64>(line.time);
    }
  }

  if (lines == lines_ && times == times_ && offset_msec == offset_msec_) return;

  lines_ = lines;
  times_ = times;
  offset_msec_ = offset_msec;
  current_line_ = -1;
  update();

}

void MiniPlayerLyrics::SetPosition(const qint64 position_msec, const qint64 length_msec) {

  qsizetype line = -1;
  if (!times_.isEmpty()) {
    const qint64 position = position_msec + offset_msec_;
    for (qsizetype i = 0; i < times_.count() && times_.at(i) <= position; ++i) line = i;
  }
  else if (!lines_.isEmpty() && length_msec > 0) {
    // Plain lyrics have no timestamps, the line in the middle follows the position in the song.
    line = qBound(static_cast<qsizetype>(0), static_cast<qsizetype>(static_cast<double>(position_msec) / static_cast<double>(length_msec) * static_cast<double>(lines_.count())), lines_.count() - 1);
  }

  if (line != current_line_) {
    current_line_ = line;
    update();
  }

}

void MiniPlayerLyrics::SetBackgroundOpacity(const int opacity) {

  background_opacity_ = opacity;
  update();

}

void MiniPlayerLyrics::paintEvent(QPaintEvent *e) {

  Q_UNUSED(e)

  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);

  // A slightly darker panel than the mini player, at least half opaque.
  QColor background = palette().color(QPalette::Window).darker(115);
  background.setAlpha(qMax(kMinimumBackgroundAlpha, background_opacity_ * 255 / 100));
  QPainterPath path;
  path.addRoundedRect(QRectF(rect()), kRadius, kRadius);
  p.fillPath(path, background);

  const QRect area = rect().adjusted(kPadding, kPadding / 2, -kPadding, -kPadding / 2);
  p.setClipRect(area);

  QColor text_color = palette().color(QPalette::WindowText);
  text_color.setAlpha(255);

  if (lines_.isEmpty()) {
    p.setPen(text_color);
    p.drawText(area, Qt::AlignCenter | Qt::TextWordWrap, tr("No lyrics"));
    return;
  }

  QFont font_normal = font();
  QFont font_current = font();
  font_current.setBold(true);
  QColor color_other = text_color;
  color_other.setAlpha(150);
  QColor color_current = synced() ? palette().color(QPalette::Highlight).lighter(150) : text_color;
  color_current.setAlpha(255);

  const int flags = Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap;
  const qsizetype center_line = qMax(static_cast<qsizetype>(0), current_line_);
  auto line_height = [&](const qsizetype i) {
    const bool current = i == current_line_ && synced();
    const QFontMetrics metrics(current ? font_current : font_normal);
    if (lines_.at(i).isEmpty()) return metrics.height() / 2;
    return metrics.boundingRect(QRect(0, 0, area.width(), 10000), flags, lines_.at(i)).height();
  };
  auto draw_line = [&](const qsizetype i, const int y, const int height) {
    const bool current = i == current_line_ && synced();
    p.setFont(current ? font_current : font_normal);
    p.setPen(current || !synced() ? (current ? color_current : text_color) : color_other);
    p.drawText(QRect(area.left(), y, area.width(), height), flags, lines_.at(i));
  };

  // The current line in the middle, the lines before it above and the ones after it below, as many as fit.
  const int center_height = line_height(center_line);
  const int center_y = area.center().y() - center_height / 2;
  draw_line(center_line, center_y, center_height);

  int y = center_y;
  for (qsizetype i = center_line - 1; i >= 0 && y > area.top(); --i) {
    const int height = line_height(i);
    y -= height;
    draw_line(i, y, height);
  }

  y = center_y + center_height;
  for (qsizetype i = center_line + 1; i < lines_.count() && y < area.bottom(); ++i) {
    const int height = line_height(i);
    draw_line(i, y, height);
    y += height;
  }

}
