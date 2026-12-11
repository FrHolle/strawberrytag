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

#include "mirrorcolumnanalyzer.h"

#include <algorithm>
#include <cmath>

#include <QWidget>
#include <QPixmap>
#include <QPainter>
#include <QPalette>
#include <QColor>
#include <QLinearGradient>
#include <QResizeEvent>

#include "engine/enginebase.h"
#include "analyzerbase.h"
#include "fht.h"

namespace {
constexpr int kRowPitch = 5;     // Preferred height of a band including the gap, in pixels.
constexpr int kMinBands = 6;
constexpr int kMaxBands = 64;
constexpr double kFirstBin = 0.7;  // The lowest bin is mostly DC, the bass starts just above it.
constexpr double kLastBinFraction = 0.8;  // The top of the spectrum is quiet in most music.
constexpr double kFallPerSecond = 1.6;  // How fast a bar shrinks, in half-widths per second.
constexpr double kPeakHoldSeconds = 0.35;
constexpr double kPeakGravity = 2.5;  // Acceleration of a falling peak, in half-widths per second squared.
}  // namespace

const char *MirrorColumnAnalyzer::kName = QT_TRANSLATE_NOOP("AnalyzerContainer", "Mirror column");

MirrorColumnAnalyzer::MirrorColumnAnalyzer(QWidget *parent)
    : AnalyzerBase(parent, 9),
      bands_(0) {

  setMinimumSize(12, 16);

}

void MirrorColumnAnalyzer::resizeEvent(QResizeEvent *e) {

  QWidget::resizeEvent(e);

  canvas_ = QPixmap(size());
  canvas_.fill(palette().color(QPalette::Window));
  layer_ = QPixmap(size());
  layer_.fill(Qt::transparent);

  LayoutBands();
  BuildBars();
  DrawCanvas();

}

void MirrorColumnAnalyzer::LayoutBands() {

  // The number of bands follows the height, the width only changes how far the bars reach.
  const int h = height();
  bands_ = std::clamp(h / kRowPitch, kMinBands, kMaxBands);

  row_y_.assign(static_cast<size_t>(bands_), 0);
  row_height_.assign(static_cast<size_t>(bands_), 1);
  const double pitch = static_cast<double>(h) / bands_;
  for (int i = 0; i < bands_; ++i) {
    const int bottom = static_cast<int>(std::lround(h - i * pitch));
    const int top = static_cast<int>(std::lround(h - (i + 1) * pitch));
    const int row = bottom - top;
    // Leave a gap between the rows when there is room for it.
    const int gap = row >= 7 ? 2 : (row >= 3 ? 1 : 0);
    row_y_[static_cast<size_t>(i)] = top + gap / 2;
    row_height_[static_cast<size_t>(i)] = std::max(1, row - gap);
  }

  level_.resize(static_cast<size_t>(bands_), 0.0);
  peak_.resize(static_cast<size_t>(bands_), 0.0);
  peak_speed_.resize(static_cast<size_t>(bands_), 0.0);
  peak_hold_.resize(static_cast<size_t>(bands_), 0.0);

}

void MirrorColumnAnalyzer::BuildBars() {

  if (width() <= 0 || height() <= 0 || bands_ <= 0) return;

  bars_ = QPixmap(size());
  bars_.fill(Qt::transparent);

  const QColor bg = palette().color(QPalette::Active, QPalette::Window);
  const bool light_background = bg.alpha() >= 128 && bg.value() > 160;
  const bool mood = built_mood_.isValid();

  int base_hue = 0, base_sat = 0, base_val = 0;
  (mood ? built_mood_ : palette().color(QPalette::Active, QPalette::Highlight)).getHsv(&base_hue, &base_sat, &base_val);
  if (base_hue < 0) base_hue = 200;  // A grey highlight has no hue, use a calm blue.
  base_sat = std::max(base_sat, 140);

  // The bass is a little warmer and the highs a little cooler than the base color, the moodbar color varies less.
  const int hue_spread = mood ? 24 : 60;

  QPainter p(&bars_);
  for (int i = 0; i < bands_; ++i) {
    const double t = bands_ > 1 ? static_cast<double>(i) / (bands_ - 1) : 0.5;
    const int hue = ((base_hue + static_cast<int>((t - 0.5) * hue_spread)) % 360 + 360) % 360;
    QColor center, tip;
    if (light_background && !mood) {
      // On a light background the bars get darker towards their tips.
      center = QColor::fromHsv(hue, base_sat / 2, 235);
      tip = QColor::fromHsv(hue, base_sat, 130);
    }
    else {
      // Deep at the center line, bright at the tips, so loud bands look hotter.
      center = QColor::fromHsv(hue, base_sat, mood ? 120 : 140);
      tip = QColor::fromHsv(hue, std::max(60, base_sat * 2 / 3), 255);
    }
    QLinearGradient gradient(0, 0, width(), 0);
    gradient.setColorAt(0.0, tip);
    gradient.setColorAt(0.5, center);
    gradient.setColorAt(1.0, tip);
    p.fillRect(0, row_y_[static_cast<size_t>(i)], width(), row_height_[static_cast<size_t>(i)], gradient);
  }
  p.end();

  if (mood) {
    peak_color_ = built_mood_.lighter(190);
  }
  else if (light_background) {
    peak_color_ = QColor::fromHsv(base_hue, base_sat, 90);
  }
  else {
    peak_color_ = QColor::fromHsv(base_hue, 40, 255);
  }

  // A faint center line keeps the column visible while it is quiet.
  spine_color_ = palette().color(QPalette::Active, QPalette::WindowText);
  spine_color_.setAlpha(45);

}

void MirrorColumnAnalyzer::paletteChange() {

  BuildBars();
  // The bars are drawn again with the new palette, without moving them, so the analyzer keeps showing them while paused.
  DrawCanvas();

}

void MirrorColumnAnalyzer::transform(Scope &s) {

  fht_->spectrum(s.data());
  fht_->scale(s.data(), 1.0F / 50);
  s.resize(static_cast<size_t>(fht_->size() / 2));

}

void MirrorColumnAnalyzer::analyze(QPainter &p, const Scope &s, const bool new_frame) {

  if (!new_frame || (engine_ && engine_->state() == EngineBase::State::Paused) || bands_ <= 0 || s.empty()) {
    p.drawPixmap(0, 0, canvas_);
    return;
  }

  if (FollowMoodColor(built_mood_)) BuildBars();

  // The bands are spread logarithmically over the spectrum, like the ear hears them.
  const double last_bin = std::max(kFirstBin + 1.0, (static_cast<double>(s.size()) - 1) * kLastBinFraction);
  const double ratio = last_bin / kFirstBin;
  const double dt = static_cast<double>(timeout()) / 1000.0;
  const double log_max = std::log10(256.0) * 1.05;

  for (int i = 0; i < bands_; ++i) {
    const size_t band = static_cast<size_t>(i);
    const double from = kFirstBin * std::pow(ratio, static_cast<double>(i) / bands_);
    const double to = kFirstBin * std::pow(ratio, static_cast<double>(i + 1) / bands_);

    // A band narrower than a bin is interpolated, a wider one takes its loudest bin.
    double value = 0.0;
    if (to - from < 1.0) {
      const double pos = (from + to) / 2.0;
      const size_t left = std::min(static_cast<size_t>(pos), s.size() - 1);
      const size_t right = std::min(left + 1, s.size() - 1);
      const double f = pos - std::floor(pos);
      value = static_cast<double>(s[left]) * (1.0 - f) + static_cast<double>(s[right]) * f;
    }
    else {
      for (size_t bin = static_cast<size_t>(std::ceil(from)); bin < static_cast<size_t>(std::ceil(to)) && bin < s.size(); ++bin) {
        value = std::max(value, static_cast<double>(s[bin]));
      }
    }

    // Music has less energy in the highs, lift them a little so the upper half of the column moves too.
    const double t = bands_ > 1 ? static_cast<double>(i) / (bands_ - 1) : 0.0;
    value *= 1.0 + 2.0 * t;

    double target = value > 0.0 ? std::log10(value * 256.0) / log_max : 0.0;
    if (!std::isfinite(target)) target = 0.0;
    target = std::clamp(target, 0.0, 1.0);

    if (target > level_[band]) {
      level_[band] = target;
    }
    else {
      level_[band] = std::max(target, level_[band] - kFallPerSecond * dt);
    }

    if (level_[band] >= peak_[band]) {
      peak_[band] = level_[band];
      peak_speed_[band] = 0.0;
      peak_hold_[band] = kPeakHoldSeconds;
    }
    else if (peak_hold_[band] > 0.0) {
      peak_hold_[band] -= dt;
    }
    else {
      peak_speed_[band] += kPeakGravity * dt;
      peak_[band] = std::max(level_[band], peak_[band] - peak_speed_[band] * dt);
    }
  }

  DrawCanvas();
  p.drawPixmap(0, 0, canvas_);

}

void MirrorColumnAnalyzer::DrawCanvas() {

  if (canvas_.isNull() || bars_.isNull() || bands_ <= 0) return;

  const bool mood = built_mood_.isValid() && !layer_.isNull();

  // Filling replaces the pixels, so a see-through background color doesn't leave the previous bars behind.
  canvas_.fill(palette().color(QPalette::Window));
  if (mood) layer_.fill(Qt::transparent);

  const int center = width() / 2;
  const double reach = std::max(0.0, static_cast<double>(width() - 1) / 2.0 - 1.0);

  {
    QPainter spine_painter(&canvas_);
    spine_painter.fillRect(center, 0, 1, height(), spine_color_);
  }

  QPainter painter(mood ? &layer_ : &canvas_);
  for (int i = 0; i < bands_; ++i) {
    const size_t band = static_cast<size_t>(i);
    const int y = row_y_[band];
    const int h = row_height_[band];

    const int length = static_cast<int>(std::lround(level_[band] * reach));
    if (length > 0) {
      const QRect rect(center - length, y, 2 * length + 1, h);
      painter.drawPixmap(rect, bars_, rect);
    }

    if (peak_[band] > 0.02) {
      const int peak = static_cast<int>(std::lround(peak_[band] * reach));
      const int mark = width() >= 40 ? 2 : 1;
      painter.fillRect(std::max(0, center - peak - mark + 1), y, mark, h, peak_color_);
      painter.fillRect(std::min(width() - mark, center + peak), y, mark, h, peak_color_);
    }
  }
  painter.end();

  if (mood) {
    QPainter composite_painter(&canvas_);
    DrawLayerWithBloom(composite_painter, layer_);
  }

}
