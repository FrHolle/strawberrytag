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

#ifndef MIRRORCOLUMNANALYZER_H
#define MIRRORCOLUMNANALYZER_H

#include <vector>

#include <QObject>
#include <QPixmap>
#include <QPainter>
#include <QColor>

#include "analyzerbase.h"

class QWidget;
class QResizeEvent;

// A vertical analyzer for narrow, tall areas: the frequency bands are stacked from the bass at the bottom to the highs at the top.
// Each band is a horizontal bar that grows from the center line to the left and right, with a falling peak mark on both sides.
class MirrorColumnAnalyzer : public AnalyzerBase {
  Q_OBJECT

 public:
  Q_INVOKABLE explicit MirrorColumnAnalyzer(QWidget *parent);

  static const char *kName;

 protected:
  void transform(Scope &s) override;
  void analyze(QPainter &p, const Scope &s, const bool new_frame) override;
  void resizeEvent(QResizeEvent *e) override;
  void paletteChange() override;

 private:
  // Splits the height into bands and works out the rows they are drawn in.
  void LayoutBands();
  // Builds the full-width gradient of every band, from the moodbar color when enabled, else from the palette.
  void BuildBars();
  // Draws the bars and peaks with their current levels on the canvas.
  void DrawCanvas();

  int bands_;
  std::vector<int> row_y_;       // Top of each band's row, band 0 is the bass at the bottom.
  std::vector<int> row_height_;
  std::vector<double> level_;    // Current half-length of each bar, 0 to 1.
  std::vector<double> peak_;     // Current position of each peak mark, 0 to 1.
  std::vector<double> peak_speed_;
  std::vector<double> peak_hold_;

  QPixmap bars_;    // The gradients of all bands, bars are cut out of it.
  QPixmap canvas_;
  QPixmap layer_;   // The bars on a transparent background, for the glow with moodbar colors.
  QColor peak_color_;
  QColor spine_color_;
  QColor built_mood_;  // Invalid while the palette colors are used.
};

#endif  // MIRRORCOLUMNANALYZER_H
