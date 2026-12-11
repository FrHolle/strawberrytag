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
#include <QWindow>
#include <QApplication>
#include <QString>
#include <QImage>
#include <QPixmap>
#include <QIcon>
#include <QSize>
#include <QPoint>
#include <QLabel>
#include <QMenu>
#include <QAction>
#include <QActionGroup>
#include <QToolButton>
#include <QSizeGrip>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPainter>
#include <QFont>
#include <QFontMetrics>
#include <QPalette>
#include <QColor>
#include <QList>
#include <QEnterEvent>
#include <QEvent>
#include <QTimer>
#include <QGraphicsDropShadowEffect>
#include <QContextMenuEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QWheelEvent>
#include <QHideEvent>
#include <QCloseEvent>
#include <QPainterPath>
#include <QPolygonF>
#include <QRegion>
#include <QBitmap>
#include <QPen>
#include <QLinearGradient>

#include "core/settings.h"
#include "core/iconloader.h"
#include "engine/enginebase.h"
#include "analyzer/analyzercontainer.h"
#include "miniplayerlyrics.h"
#include "constants/miniplayersettings.h"
#include "miniplayer.h"

using namespace Qt::Literals::StringLiterals;

namespace {
constexpr int kMargin = 6;
constexpr int kDefaultWidth = 460;
constexpr int kDefaultHeight = 84;
constexpr int kOpacities[] = { 100, 90, 75, 60, 40 };
constexpr int kBackgroundOpacityHalf = 50;
constexpr int kLyricsUpdateMsec = 200;

// The drop shape.
constexpr int kDropWidth = 220;     // Size when the drop is chosen in a mini player that is wider than high.
constexpr int kDropHeight = 520;
constexpr double kDropPad = 3.0;    // Room around the outline for the soft edge.
constexpr int kDropRing = 6;        // Gap between the cover and the edge of the head.
constexpr int kBeadSize = 28;
constexpr int kBeadIconSize = 16;
constexpr int kButtonIconSize = 22;
constexpr int kSpinIntervalMsec = 40;
constexpr double kSpinSecondsPerTurn = 6.0;

// The head is a circle at the top, the belly the lower half of an ellipse at the bottom, the sides join them in a soft curve.
struct DropGeometry {
  double cx;   // Middle.
  double rh;   // Radius of the head.
  double cyh;  // Center of the head.
  double rb;   // Half width of the belly.
  double rby;  // Half height of the belly.
  double cyb;  // Center of the belly.
};

DropGeometry ComputeDropGeometry(const QSize &size) {

  const double w = qMax(1.0, size.width() - 2 * kDropPad);
  const double h = qMax(1.0, size.height() - 2 * kDropPad);
  DropGeometry g{};
  g.cx = size.width() / 2.0;
  g.rb = w / 2.0;
  g.rh = qMin(g.rb * 0.64, h * 0.2);
  g.cyh = kDropPad + g.rh;
  g.rby = qMin(g.rb * 1.1, h * 0.3);
  g.cyb = kDropPad + h - g.rby;
  return g;

}

}  // namespace

namespace {

// A label which shortens its text with an ellipsis to its current width, the whole text is in the tooltip then.
class ElidedLabel : public QLabel {
 public:
  explicit ElidedLabel(QWidget *parent) : QLabel(parent) {}
  void SetFullText(const QString &text) {
    full_text_ = text;
    Elide();
  }

 protected:
  void resizeEvent(QResizeEvent *e) override {
    QLabel::resizeEvent(e);
    Elide();
  }

 private:
  void Elide() {
    const QString text = fontMetrics().elidedText(full_text_, Qt::ElideRight, width());
    setText(text);
    setToolTip(text == full_text_ ? QString() : full_text_);
  }
  QString full_text_;
};

}  // namespace

MiniPlayer::MiniPlayer(QWidget *parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint),
      main_layout_(new QVBoxLayout(this)),
      top_layout_(new QBoxLayout(QBoxLayout::LeftToRight)),
      text_layout_(nullptr),
      text_widget_(new QWidget(this)),
      cover_label_(new QLabel(this)),
      lyrics_widget_(new MiniPlayerLyrics(this)),
      show_lyrics_action_(nullptr),
      lyrics_timer_(new QTimer(this)),
      click_timer_(new QTimer(this)),
      title_label_(new ElidedLabel(text_widget_)),
      artist_label_(new ElidedLabel(text_widget_)),
      album_label_(new ElidedLabel(text_widget_)),
      buttons_widget_(new QWidget(this)),
      previous_button_(new QToolButton(buttons_widget_)),
      play_pause_button_(new QToolButton(buttons_widget_)),
      next_button_(new QToolButton(buttons_widget_)),
      analyzer_(new AnalyzerContainer(this, QString::fromLatin1(MiniPlayerSettings::kAnalyzerSettingsGroup))),
      size_grip_(new QSizeGrip(this)),
      menu_(new QMenu(tr("Mini player"), this)),
      show_cover_(MiniPlayerSettings::kDefaultShowCover),
      show_title_(MiniPlayerSettings::kDefaultShowTitle),
      show_artist_(MiniPlayerSettings::kDefaultShowArtist),
      show_album_(MiniPlayerSettings::kDefaultShowAlbum),
      show_buttons_(MiniPlayerSettings::kDefaultShowButtons),
      show_analyzer_(MiniPlayerSettings::kDefaultShowAnalyzer),
      stay_on_top_(MiniPlayerSettings::kDefaultStayOnTop),
      show_when_minimized_(MiniPlayerSettings::kDefaultShowWhenMinimized),
      opacity_(MiniPlayerSettings::kDefaultOpacity),
      analyzer_below_(MiniPlayerSettings::kDefaultAnalyzerBelow),
      background_opacity_(MiniPlayerSettings::kDefaultBackgroundOpacity),
      hovered_(false),
      show_lyrics_(MiniPlayerSettings::kDefaultShowLyrics),
      portrait_(false),
      drop_shape_(MiniPlayerSettings::kDefaultShape == MiniPlayerSettings::kShapeDrop),
      drop_active_(false),
      spin_cover_(MiniPlayerSettings::kDefaultSpinCover),
      spin_angle_(0.0),
      spin_timer_(new QTimer(this)),
      pressed_(false) {

  // Needed for the see-through background, it has to be set before the window is created.
  // The window always has an alpha channel, the background is painted with the chosen opacity.
  setAttribute(Qt::WA_TranslucentBackground);
  setWindowTitle(tr("Mini player"));
  setMinimumSize(120, 40);

  Load();

  // Cover or lyrics, then the text with the buttons below it, the analyzer beside them or below them.
  // When the mini player is higher than wide, all of them are below each other, see UpdateLayout().
  main_layout_->setContentsMargins(kMargin, kMargin, kMargin, kMargin);
  main_layout_->setSpacing(kMargin);
  top_layout_->setContentsMargins(0, 0, 0, 0);
  top_layout_->setSpacing(kMargin);
  main_layout_->addLayout(top_layout_, 1);

  // The lyrics take the place of the cover, a click on either switches between them.
  cover_label_->setAlignment(Qt::AlignCenter);
  cover_label_->setToolTip(tr("Click to show the lyrics"));
  top_layout_->addWidget(cover_label_);
  lyrics_widget_->setToolTip(tr("Click to show the cover"));
  top_layout_->addWidget(lyrics_widget_, 4);

  lyrics_timer_->setInterval(kLyricsUpdateMsec);
  QObject::connect(lyrics_timer_, &QTimer::timeout, this, &MiniPlayer::UpdateLyricsPosition);
  spin_timer_->setInterval(kSpinIntervalMsec);
  QObject::connect(spin_timer_, &QTimer::timeout, this, &MiniPlayer::SpinCover);
  click_timer_->setSingleShot(true);
  click_timer_->setInterval(QApplication::doubleClickInterval());
  QObject::connect(click_timer_, &QTimer::timeout, this, [this]() { SetShowLyrics(!show_lyrics_); });

  // The labels must not widen the window, the text is elided instead.
  text_layout_ = new QVBoxLayout(text_widget_);
  text_layout_->setContentsMargins(0, 0, 0, 0);
  text_layout_->setSpacing(0);
  QFont title_font = title_label_->font();
  title_font.setBold(true);
  title_label_->setFont(title_font);
  for (QLabel *label : { title_label_, artist_label_, album_label_ }) {
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    label->setTextFormat(Qt::PlainText);
    text_layout_->addWidget(label);
  }
  text_widget_->setMinimumWidth(40);
  text_widget_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Maximum);
  top_layout_->addWidget(text_widget_, 3);

  // The buttons belong to the text, right below the title, artist and album.
  QHBoxLayout *buttons_layout = new QHBoxLayout(buttons_widget_);
  buttons_layout->setContentsMargins(0, 0, 0, 0);
  buttons_layout->setSpacing(0);
  for (QToolButton *button : { previous_button_, play_pause_button_, next_button_ }) {
    button->setAutoRaise(true);
    button->setToolButtonStyle(Qt::ToolButtonIconOnly);
    button->setIconSize(QSize(kButtonIconSize, kButtonIconSize));
    buttons_layout->addWidget(button);
  }
  buttons_widget_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
  text_layout_->addSpacing(2);
  text_layout_->addWidget(buttons_widget_);
  text_layout_->addStretch();

  analyzer_->setMinimumSize(60, 20);
  top_layout_->addWidget(analyzer_, 3);
  QObject::connect(analyzer_, &AnalyzerContainer::WheelEvent, this, &MiniPlayer::WheelEvent);

  size_grip_->resize(size_grip_->sizeHint());

  // Context menu, also at the top of the analyzer's own menu.
  menu_->addAction(IconLoader::Load(u"strawberry"_s), tr("Show main window"), this, &MiniPlayer::ShowMainWindowRequested);
  menu_->addSeparator();
  AddToggle(tr("Show cover"), &show_cover_);
  show_lyrics_action_ = menu_->addAction(tr("Show lyrics instead of the cover"));
  show_lyrics_action_->setCheckable(true);
  show_lyrics_action_->setChecked(show_lyrics_);
  QObject::connect(show_lyrics_action_, &QAction::toggled, this, &MiniPlayer::SetShowLyrics);
  AddToggle(tr("Show title"), &show_title_);
  AddToggle(tr("Show artist"), &show_artist_);
  AddToggle(tr("Show album"), &show_album_);
  AddToggle(tr("Show playback buttons"), &show_buttons_);
  AddToggle(tr("Show analyzer"), &show_analyzer_);
  menu_->addSeparator();
  QAction *stay_on_top_action = menu_->addAction(tr("Always on top"));
  stay_on_top_action->setCheckable(true);
  QAction *show_when_minimized_action = menu_->addAction(tr("Show when the main window is minimized"));
  show_when_minimized_action->setCheckable(true);
  QActionGroup *position_group = AddChoices(menu_->addMenu(tr("Analyzer position")), { { tr("Beside the other elements"), 0 }, { tr("Below the other elements"), 1 } }, analyzer_below_ ? 1 : 0);
  QActionGroup *shape_group = AddChoices(menu_->addMenu(tr("Shape")), { { tr("Rectangle"), MiniPlayerSettings::kShapeRectangle }, { tr("Drop"), MiniPlayerSettings::kShapeDrop } }, drop_shape_ ? MiniPlayerSettings::kShapeDrop : MiniPlayerSettings::kShapeRectangle);
  QAction *spin_cover_action = menu_->addAction(tr("Spin the cover like a CD in the drop"));
  spin_cover_action->setCheckable(true);
  spin_cover_action->setChecked(spin_cover_);
  QObject::connect(spin_cover_action, &QAction::toggled, this, [this](const bool checked) {
    spin_cover_ = checked;
    if (!spin_cover_) spin_angle_ = 0.0;
    UpdateCover();
    Save();
  });
  QActionGroup *background_group = AddChoices(menu_->addMenu(tr("Background")), { { tr("Opaque"), 100 }, { tr("Semi-transparent"), kBackgroundOpacityHalf }, { tr("Transparent"), 0 } }, background_opacity_);
  QList<std::pair<QString, int>> opacities;
  for (const int opacity : kOpacities) opacities << std::make_pair(tr("%1 %").arg(opacity), opacity);
  QActionGroup *opacity_group = AddChoices(menu_->addMenu(tr("Opacity")), opacities, opacity_);
  menu_->addSeparator();
  menu_->addAction(tr("Close mini player"), this, &MiniPlayer::hide);
  analyzer_->AddMenu(menu_);

  stay_on_top_action->setChecked(stay_on_top_);
  show_when_minimized_action->setChecked(show_when_minimized_);
  QObject::connect(stay_on_top_action, &QAction::toggled, this, [this](const bool checked) {
    SetStayOnTop(checked);
    Save();
  });
  QObject::connect(show_when_minimized_action, &QAction::toggled, this, [this](const bool checked) {
    show_when_minimized_ = checked;
    Save();
  });
  QObject::connect(opacity_group, &QActionGroup::triggered, this, [this](QAction *action) {
    opacity_ = action->data().toInt();
    setWindowOpacity(opacity_ / 100.0);
    Save();
  });
  QObject::connect(position_group, &QActionGroup::triggered, this, [this](QAction *action) {
    SetAnalyzerBelow(action->data().toInt() == 1);
    Save();
  });
  QObject::connect(shape_group, &QActionGroup::triggered, this, [this](QAction *action) {
    SetDropShape(action->data().toInt() == MiniPlayerSettings::kShapeDrop);
    Save();
  });
  QObject::connect(background_group, &QActionGroup::triggered, this, [this](QAction *action) {
    SetBackgroundOpacity(action->data().toInt());
    Save();
  });

  SetAnalyzerBelow(analyzer_below_);
  SetBackgroundOpacity(background_opacity_);
  SetStayOnTop(stay_on_top_);
  setWindowOpacity(opacity_ / 100.0);
  ApplyVisibility();
  UpdateShape(true);
  Stopped();

}

MiniPlayer::~MiniPlayer() = default;

void MiniPlayer::Load() {

  Settings s;
  s.beginGroup(MiniPlayerSettings::kSettingsGroup);
  show_cover_ = s.value(MiniPlayerSettings::kShowCover, MiniPlayerSettings::kDefaultShowCover).toBool();
  show_title_ = s.value(MiniPlayerSettings::kShowTitle, MiniPlayerSettings::kDefaultShowTitle).toBool();
  show_artist_ = s.value(MiniPlayerSettings::kShowArtist, MiniPlayerSettings::kDefaultShowArtist).toBool();
  show_album_ = s.value(MiniPlayerSettings::kShowAlbum, MiniPlayerSettings::kDefaultShowAlbum).toBool();
  show_buttons_ = s.value(MiniPlayerSettings::kShowButtons, MiniPlayerSettings::kDefaultShowButtons).toBool();
  show_analyzer_ = s.value(MiniPlayerSettings::kShowAnalyzer, MiniPlayerSettings::kDefaultShowAnalyzer).toBool();
  stay_on_top_ = s.value(MiniPlayerSettings::kStayOnTop, MiniPlayerSettings::kDefaultStayOnTop).toBool();
  show_when_minimized_ = s.value(MiniPlayerSettings::kShowWhenMinimized, MiniPlayerSettings::kDefaultShowWhenMinimized).toBool();
  opacity_ = qBound(20, s.value(MiniPlayerSettings::kOpacity, MiniPlayerSettings::kDefaultOpacity).toInt(), 100);
  analyzer_below_ = s.value(MiniPlayerSettings::kAnalyzerBelow, MiniPlayerSettings::kDefaultAnalyzerBelow).toBool();
  background_opacity_ = qBound(0, s.value(MiniPlayerSettings::kBackgroundOpacity, MiniPlayerSettings::kDefaultBackgroundOpacity).toInt(), 100);
  show_lyrics_ = s.value(MiniPlayerSettings::kShowLyrics, MiniPlayerSettings::kDefaultShowLyrics).toBool();
  spin_cover_ = s.value(MiniPlayerSettings::kSpinCover, MiniPlayerSettings::kDefaultSpinCover).toBool();
  drop_shape_ = s.value(MiniPlayerSettings::kShape, MiniPlayerSettings::kDefaultShape).toInt() == MiniPlayerSettings::kShapeDrop;
  const QByteArray geometry = s.value(MiniPlayerSettings::kGeometry).toByteArray();
  s.endGroup();

  if (geometry.isEmpty() || !restoreGeometry(geometry)) {
    resize(kDefaultWidth, kDefaultHeight);
  }

}

void MiniPlayer::Save() {

  Settings s;
  s.beginGroup(MiniPlayerSettings::kSettingsGroup);
  s.setValue(MiniPlayerSettings::kShowCover, show_cover_);
  s.setValue(MiniPlayerSettings::kShowTitle, show_title_);
  s.setValue(MiniPlayerSettings::kShowArtist, show_artist_);
  s.setValue(MiniPlayerSettings::kShowAlbum, show_album_);
  s.setValue(MiniPlayerSettings::kShowButtons, show_buttons_);
  s.setValue(MiniPlayerSettings::kShowAnalyzer, show_analyzer_);
  s.setValue(MiniPlayerSettings::kStayOnTop, stay_on_top_);
  s.setValue(MiniPlayerSettings::kShowWhenMinimized, show_when_minimized_);
  s.setValue(MiniPlayerSettings::kOpacity, opacity_);
  s.setValue(MiniPlayerSettings::kAnalyzerBelow, analyzer_below_);
  s.setValue(MiniPlayerSettings::kBackgroundOpacity, background_opacity_);
  s.setValue(MiniPlayerSettings::kShowLyrics, show_lyrics_);
  s.setValue(MiniPlayerSettings::kSpinCover, spin_cover_);
  s.setValue(MiniPlayerSettings::kShape, drop_shape_ ? MiniPlayerSettings::kShapeDrop : MiniPlayerSettings::kShapeRectangle);
  if (isVisible()) s.setValue(MiniPlayerSettings::kGeometry, saveGeometry());
  s.endGroup();

}

QAction *MiniPlayer::AddToggle(const QString &text, bool *value) {

  QAction *action = menu_->addAction(text);
  action->setCheckable(true);
  action->setChecked(*value);
  QObject::connect(action, &QAction::toggled, this, [this, value](const bool checked) {
    *value = checked;
    ApplyVisibility();
    Save();
  });

  return action;

}

void MiniPlayer::ApplyVisibility() {

  // In the drop the cover stays in the head and the lyrics take the place of the analyzer in the belly.
  cover_label_->setVisible(show_cover_ && (!show_lyrics_ || drop_active_));
  lyrics_widget_->setVisible(show_cover_ && show_lyrics_);
  if (lyrics_widget_->isVisibleTo(this)) {
    lyrics_timer_->start();
    UpdateLyricsPosition();
  }
  else {
    lyrics_timer_->stop();
  }
  title_label_->setVisible(show_title_);
  artist_label_->setVisible(show_artist_);
  album_label_->setVisible(show_album_);
  const bool show_buttons = show_buttons_ && play_pause_button_->defaultAction();
  if (drop_active_) {
    buttons_widget_->setVisible(false);
    for (QToolButton *button : { previous_button_, play_pause_button_, next_button_ }) button->setVisible(show_buttons);
    text_widget_->setVisible(show_title_ || show_artist_ || show_album_);
    analyzer_->setVisible(show_analyzer_ && !lyrics_widget_->isVisibleTo(this));
  }
  else {
    buttons_widget_->setVisible(show_buttons);
    text_widget_->setVisible(show_title_ || show_artist_ || show_album_ || show_buttons);
    analyzer_->setVisible(show_analyzer_);
  }
  UpdateCover();
  UpdateLabels();
  if (drop_active_) LayoutDrop();

}

void MiniPlayer::SetStayOnTop(const bool stay_on_top) {

  stay_on_top_ = stay_on_top;
  const bool visible = isVisible();
  setWindowFlag(Qt::WindowStaysOnTopHint, stay_on_top_);
  // Changing the window flags hides the window.
  if (visible) show();

}

QActionGroup *MiniPlayer::AddChoices(QMenu *menu, const QList<std::pair<QString, int>> &choices, const int current) {

  QActionGroup *group = new QActionGroup(this);
  for (const std::pair<QString, int> &choice : choices) {
    QAction *action = menu->addAction(choice.first);
    action->setCheckable(true);
    action->setData(choice.second);
    action->setChecked(choice.second == current);
    group->addAction(action);
  }

  return group;

}

void MiniPlayer::SetAnalyzerBelow(const bool below) {

  analyzer_below_ = below;

  if (below) {
    top_layout_->removeWidget(analyzer_);
    main_layout_->addWidget(analyzer_, 1);
  }
  else {
    main_layout_->removeWidget(analyzer_);
    top_layout_->addWidget(analyzer_, 3);
  }

  UpdateLayout();

}

void MiniPlayer::UpdateLayout() {

  portrait_ = height() > width();

  if (drop_active_) {
    for (QLabel *label : { title_label_, artist_label_, album_label_ }) {
      label->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    }
    UpdateTextWidth();
    UpdateCover();
    LayoutDrop();
    return;
  }

  top_layout_->setDirection(portrait_ ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
  main_layout_->setStretchFactor(top_layout_, analyzer_below_ ? 0 : 1);

  // Side by side everything starts at the left edge, below each other it's centered, so all edges line up with the analyzer.
  const Qt::Alignment horizontal = portrait_ ? Qt::AlignHCenter : Qt::AlignLeft;
  top_layout_->setAlignment(cover_label_, portrait_ ? Qt::AlignHCenter : (Qt::AlignLeft | Qt::AlignTop));
  top_layout_->setAlignment(text_widget_, portrait_ ? Qt::Alignment() : Qt::AlignTop);
  for (QLabel *label : { title_label_, artist_label_, album_label_ }) {
    label->setAlignment(horizontal | Qt::AlignVCenter);
  }
  text_layout_->setAlignment(buttons_widget_, horizontal);

  // Below each other only the analyzer grows.
  // Side by side with the analyzer, the analyzer takes the width the text doesn't need, the lyrics get a share of it.
  const bool analyzer_beside = !portrait_ && !analyzer_below_;
  top_layout_->setStretchFactor(lyrics_widget_, portrait_ ? 0 : (analyzer_beside ? 2 : 4));
  top_layout_->setStretchFactor(text_widget_, portrait_ || analyzer_beside ? 0 : 3);
  if (!analyzer_below_) top_layout_->setStretchFactor(analyzer_, portrait_ ? 1 : 3);

  UpdateTextWidth();
  UpdateCover();

}

void MiniPlayer::UpdateTextWidth() {

  if (drop_active_ || portrait_ || analyzer_below_ || !show_analyzer_) {
    text_widget_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Maximum);
    text_widget_->setMinimumWidth(40);
    text_widget_->setMaximumWidth(QWIDGETSIZE_MAX);
    return;
  }

  // The widest of the full texts and the buttons, but at most 40 % of the mini player, longer texts are shortened.
  int text_width = buttons_widget_->isVisibleTo(this) ? buttons_widget_->sizeHint().width() : 0;
  const QList<std::pair<QLabel*, QString>> labels = { { title_label_, title_ }, { artist_label_, artist_ }, { album_label_, album_ } };
  for (const std::pair<QLabel*, QString> &label : labels) {
    if (label.first->isVisibleTo(this)) text_width = qMax(text_width, label.first->fontMetrics().horizontalAdvance(label.second) + 2);
  }
  text_width = qBound(40, text_width, qMax(40, width() * 2 / 5));
  // An ignored width would let the analyzer start right after the cover, on top of the text.
  text_widget_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Maximum);
  text_widget_->setFixedWidth(text_width);

}

void MiniPlayer::SetBackgroundOpacity(const int opacity) {

  background_opacity_ = opacity;

  // The analyzers paint their background with the window color, so they become see-through too.
  QPalette p = palette();
  for (const QPalette::ColorGroup group : { QPalette::Active, QPalette::Inactive, QPalette::Disabled }) {
    QColor color = p.color(group, QPalette::Window);
    color.setAlpha(qBound(0, opacity * 255 / 100, 255));
    p.setColor(group, QPalette::Window, color);
  }
  setPalette(p);
  lyrics_widget_->SetBackgroundOpacity(opacity);

  // On a see-through background a shadow keeps the title, artist and album readable on any desktop.
  if (opacity < 100) {
    QGraphicsDropShadowEffect *shadow = new QGraphicsDropShadowEffect(text_widget_);
    shadow->setBlurRadius(6);
    shadow->setOffset(1, 1);
    shadow->setColor(QColor(0, 0, 0, 220));
    text_widget_->setGraphicsEffect(shadow);
  }
  else {
    text_widget_->setGraphicsEffect(nullptr);
  }
  update();

}

void MiniPlayer::Popup() {

  setWindowState(windowState() & ~Qt::WindowMinimized);
  show();
  raise();

}

void MiniPlayer::SetEngine(SharedPtr<EngineBase> engine) {
  engine_ = engine;
  analyzer_->SetEngine(engine);
}

void MiniPlayer::SetShowLyrics(const bool show_lyrics) {

  if (show_lyrics == show_lyrics_) return;
  show_lyrics_ = show_lyrics;
  if (show_lyrics_action_ && show_lyrics_action_->isChecked() != show_lyrics_) show_lyrics_action_->setChecked(show_lyrics_);
  ApplyVisibility();
  Save();

}

void MiniPlayer::SetLyrics(const QString &lyrics, const Utilities::LRCLines &synced_lyrics_lines, const qint64 offset_msec) {

  lyrics_widget_->SetLyrics(lyrics, synced_lyrics_lines, offset_msec);
  UpdateLyricsPosition();

}

void MiniPlayer::UpdateLyricsPosition() {

  if (!engine_ || !lyrics_widget_->isVisible()) return;

  const bool active = engine_->state() == EngineBase::State::Playing || engine_->state() == EngineBase::State::Paused;
  lyrics_widget_->SetPosition(active ? engine_->position_nanosec() / 1000000 : 0, active ? engine_->length_nanosec() / 1000000 : 0);

}

void MiniPlayer::SetPlaybackActions(QAction *previous, QAction *play_pause, QAction *next) {

  previous_button_->setDefaultAction(previous);
  play_pause_button_->setDefaultAction(play_pause);
  next_button_->setDefaultAction(next);
  ApplyVisibility();

}

void MiniPlayer::SongChanged(const Song &song) {

  // The cover of the new song is sent separately.
  if (song.artist() != artist_ || song.album() != album_) cover_ = QImage();
  title_ = song.PrettyTitle();
  artist_ = song.artist();
  album_ = song.album();
  UpdateLabels();
  UpdateCover();

}

void MiniPlayer::AlbumCoverLoaded(const Song &song, const QImage &image) {

  Q_UNUSED(song)
  cover_ = image;
  UpdateCover();

}

void MiniPlayer::Stopped() {

  spin_angle_ = 0.0;
  title_ = tr("Not playing");
  artist_.clear();
  album_.clear();
  cover_ = QImage();
  lyrics_widget_->SetLyrics(QString(), Utilities::LRCLines(), 0);
  UpdateLabels();
  UpdateCover();

}

void MiniPlayer::UpdateLabels() {

  static_cast<ElidedLabel*>(title_label_)->SetFullText(title_);
  static_cast<ElidedLabel*>(artist_label_)->SetFullText(artist_);
  static_cast<ElidedLabel*>(album_label_)->SetFullText(album_);
  UpdateTextWidth();

}

void MiniPlayer::UpdateCover() {

  if (!show_cover_) return;

  int size = 0;
  int lyrics_height = 0;
  if (drop_active_) {
    // The cover fills the round head, the lyrics get their height in LayoutDrop().
    const DropGeometry g = ComputeDropGeometry(this->size());
    size = qMax(16, static_cast<int>(2 * (g.rh - kDropRing)));
    lyrics_height = lyrics_widget_->height();
  }
  else if (portrait_) {
    // Below each other the cover gets the full width, as far as the height allows, the analyzer gets the other half of the height.
    int height_left = height() - 2 * kMargin;
    if (text_widget_->isVisibleTo(this)) height_left -= text_widget_->sizeHint().height() + kMargin;
    if (show_analyzer_) height_left = (height_left - kMargin) / 2;
    lyrics_height = qMax(16, height_left);
    size = qMax(16, qMin(width() - 2 * kMargin, height_left));
  }
  else {
    // Below the cover the analyzer gets the other half of the height.
    size = height() - 2 * kMargin;
    if (analyzer_below_ && show_analyzer_) size = (size - kMargin) / 2;
    size = qMax(16, size);
    lyrics_height = size;
  }
  cover_label_->setFixedSize(size, size);
  lyrics_widget_->setFixedHeight(lyrics_height);

  QPixmap pixmap;
  if (cover_.isNull()) {
    pixmap = IconLoader::Load(u"strawberry"_s).pixmap(drop_active_ ? size * 2 / 3 : size, drop_active_ ? size * 2 / 3 : size);
  }
  else if (drop_active_) {
    // In the drop the cover is cut to a circle, filling it without bars at the sides.
    const int pixels = static_cast<int>(size * devicePixelRatio());
    const QImage scaled = cover_.scaled(pixels, pixels, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    pixmap = QPixmap(pixels, pixels);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath circle;
    circle.addEllipse(QRectF(0, 0, pixels, pixels));
    p.setClipPath(circle);
    p.drawImage((pixels - scaled.width()) / 2, (pixels - scaled.height()) / 2, scaled);
    p.end();
    pixmap.setDevicePixelRatio(devicePixelRatio());
  }
  else {
    pixmap = QPixmap::fromImage(cover_.scaled(size * devicePixelRatio(), size * devicePixelRatio(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    pixmap.setDevicePixelRatio(devicePixelRatio());
  }

  if (drop_active_) {
    cover_round_ = pixmap;
    DrawSpinningCover();
    if (spin_cover_ && !cover_.isNull()) {
      spin_timer_->start();
    }
    else {
      spin_timer_->stop();
    }
    return;
  }

  spin_timer_->stop();
  cover_label_->setPixmap(pixmap);

}

void MiniPlayer::contextMenuEvent(QContextMenuEvent *e) {

  menu_->popup(e->globalPos());
  e->accept();

}

void MiniPlayer::mousePressEvent(QMouseEvent *e) {

  if (e->button() == Qt::LeftButton) {
    pressed_ = true;
    press_pos_ = e->globalPosition().toPoint();
    e->accept();
    return;
  }

  QWidget::mousePressEvent(e);

}

void MiniPlayer::mouseMoveEvent(QMouseEvent *e) {

  // Moving through the window manager also works where windows can't place themselves, for example under Wayland.
  if (pressed_ && (e->buttons() & Qt::LeftButton) && (e->globalPosition().toPoint() - press_pos_).manhattanLength() >= QApplication::startDragDistance()) {
    pressed_ = false;
    if (windowHandle()) windowHandle()->startSystemMove();
    e->accept();
    return;
  }

  QWidget::mouseMoveEvent(e);

}

void MiniPlayer::mouseReleaseEvent(QMouseEvent *e) {

  // A click on the cover or the lyrics switches between them, after the time for a double click, which shows the main window instead.
  if (pressed_ && e->button() == Qt::LeftButton) {
    QWidget *child = childAt(e->position().toPoint());
    if (child && (child == cover_label_ || child == lyrics_widget_)) click_timer_->start();
  }

  pressed_ = false;
  QWidget::mouseReleaseEvent(e);
  Save();

}

void MiniPlayer::mouseDoubleClickEvent(QMouseEvent *e) {

  if (e->button() == Qt::LeftButton) {
    pressed_ = false;
    click_timer_->stop();
    Q_EMIT ShowMainWindowRequested();
    e->accept();
    return;
  }

  QWidget::mouseDoubleClickEvent(e);

}

void MiniPlayer::wheelEvent(QWheelEvent *e) {

  Q_EMIT WheelEvent(e->angleDelta().y());
  e->accept();

}

void MiniPlayer::enterEvent(QEnterEvent *e) {

  hovered_ = true;
  if (background_opacity_ == 0) update();
  QWidget::enterEvent(e);

}

void MiniPlayer::leaveEvent(QEvent *e) {

  hovered_ = false;
  if (background_opacity_ == 0) update();
  QWidget::leaveEvent(e);

}

void MiniPlayer::paintEvent(QPaintEvent *e) {

  Q_UNUSED(e)

  QPainter p(this);

  if (drop_active_) {
    p.setRenderHint(QPainter::Antialiasing);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(rect(), Qt::transparent);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);

    const QPainterPath path = DropPath();
    p.fillPath(path, palette().color(QPalette::Window));

    // The analyzer paints the same window color, so the belly has no seam where it starts.
    const DropGeometry g = ComputeDropGeometry(size());

    // Without a background the edge only shows while the mouse is over the mini player, so it can be found and moved.
    if (background_opacity_ > 0 || hovered_) {
      QLinearGradient edge(0, 0, width(), height());
      QColor light = palette().color(QPalette::Active, QPalette::Highlight).lighter(150);
      light.setAlpha(220);
      QColor dark = palette().color(QPalette::Active, QPalette::Shadow);
      dark.setAlpha(200);
      edge.setColorAt(0.0, light);
      edge.setColorAt(1.0, dark);
      p.setPen(QPen(QBrush(edge), 2.0));
      p.setBrush(Qt::NoBrush);
      p.drawPath(path);

      if (cover_label_->isVisible()) {
        QColor ring = palette().color(QPalette::Active, QPalette::Highlight);
        ring.setAlpha(170);
        p.setPen(QPen(ring, 2.0));
        const double radius = cover_label_->width() / 2.0 + 2.0;
        p.drawEllipse(QPointF(g.cx, g.cyh), radius, radius);
      }
    }
    return;
  }

  p.setCompositionMode(QPainter::CompositionMode_Source);
  p.fillRect(rect(), palette().color(QPalette::Window));
  p.setCompositionMode(QPainter::CompositionMode_SourceOver);

  // Without a background the border only shows while the mouse is over the mini player, so it can be found and moved.
  if (background_opacity_ > 0 || hovered_) {
    p.setPen(palette().color(QPalette::Mid));
    p.drawRect(rect().adjusted(0, 0, -1, -1));
  }

}

void MiniPlayer::resizeEvent(QResizeEvent *e) {

  QWidget::resizeEvent(e);

  size_grip_->move(width() - size_grip_->width(), height() - size_grip_->height());
  size_grip_->raise();
  if (drop_shape_ && (height() > width()) != drop_active_) {
    UpdateShape();
  }
  else if (drop_active_) {
    UpdateCover();
    LayoutDrop();
  }
  else if ((height() > width()) != portrait_) {
    UpdateLayout();
  }
  else {
    UpdateTextWidth();
    UpdateCover();
  }

}

void MiniPlayer::hideEvent(QHideEvent *e) {

  Settings s;
  s.beginGroup(MiniPlayerSettings::kSettingsGroup);
  s.setValue(MiniPlayerSettings::kGeometry, saveGeometry());
  s.endGroup();

  QWidget::hideEvent(e);

}

void MiniPlayer::closeEvent(QCloseEvent *e) {

  // Closing only hides the mini player, it must never end the application.
  e->ignore();
  hide();

}

void MiniPlayer::SetDropShape(const bool drop) {

  drop_shape_ = drop;
  // The drop needs a mini player that is higher than wide.
  if (drop_shape_ && height() <= width()) resize(kDropWidth, kDropHeight);
  UpdateShape(true);

}

void MiniPlayer::UpdateShape(const bool force) {

  const bool active = drop_shape_ && height() > width();
  if (active == drop_active_ && !force) return;
  drop_active_ = active;

  // In the drop the elements are placed by LayoutDrop(), the layouts only arrange the rectangle.
  main_layout_->setEnabled(!drop_active_);
  SetBeads(drop_active_);

  if (!drop_active_) {
    clearMask();
    analyzer_->clearMask();
    lyrics_widget_->clearMask();
    lyrics_widget_->setMinimumHeight(0);
    lyrics_widget_->setMaximumHeight(QWIDGETSIZE_MAX);
  }

  ApplyVisibility();
  UpdateLayout();
  if (!drop_active_) main_layout_->activate();
  update();

}

void MiniPlayer::SetBeads(const bool beads) {

  QHBoxLayout *buttons_layout = static_cast<QHBoxLayout*>(buttons_widget_->layout());
  for (QToolButton *button : { previous_button_, play_pause_button_, next_button_ }) {
    if (beads) {
      if (button->parentWidget() == this) continue;
      buttons_layout->removeWidget(button);
      button->setParent(this);
      button->setIconSize(QSize(kBeadIconSize, kBeadIconSize));
      button->setFixedSize(kBeadSize, kBeadSize);
      // A round bead in the color of the buttons, visible on any background.
      QColor fill = palette().color(QPalette::Active, QPalette::Button);
      QColor border = palette().color(QPalette::Active, QPalette::Highlight);
      button->setStyleSheet(u"QToolButton { border-radius: %1px; background-color: rgba(%2, %3, %4, 215); border: 1px solid rgba(%5, %6, %7, 200); } QToolButton:hover { border-width: 2px; }"_s.arg(kBeadSize / 2).arg(fill.red()).arg(fill.green()).arg(fill.blue()).arg(border.red()).arg(border.green()).arg(border.blue()));
      button->show();
      button->raise();
    }
    else {
      if (button->parentWidget() == buttons_widget_) continue;
      button->setStyleSheet(QString());
      button->setMinimumSize(0, 0);
      button->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
      button->setIconSize(QSize(kButtonIconSize, kButtonIconSize));
      buttons_layout->addWidget(button);
      button->show();
    }
  }

}

QPainterPath MiniPlayer::DropPath() const {

  const DropGeometry g = ComputeDropGeometry(size());
  const QRectF head(g.cx - g.rh, g.cyh - g.rh, 2 * g.rh, 2 * g.rh);
  const QRectF belly(g.cx - g.rb, g.cyb - g.rby, 2 * g.rb, 2 * g.rby);
  const double neck = g.cyb - g.cyh;

  QPainterPath path;
  path.moveTo(g.cx, g.cyh - g.rh);
  path.arcTo(head, 90, -90);
  // The sides leave the head straight down and reach the belly straight down, so the outline has no corners.
  path.cubicTo(QPointF(g.cx + g.rh, g.cyh + neck * 0.45), QPointF(g.cx + g.rb, g.cyb - neck * 0.45), QPointF(g.cx + g.rb, g.cyb));
  path.arcTo(belly, 0, -180);
  path.cubicTo(QPointF(g.cx - g.rb, g.cyb - neck * 0.45), QPointF(g.cx - g.rh, g.cyh + neck * 0.45), QPointF(g.cx - g.rh, g.cyh));
  path.arcTo(head, 180, -90);
  path.closeSubpath();
  return path;

}

double MiniPlayer::DropHalfWidthAt(const QPainterPath &path, const double y) const {

  const QPolygonF polygon = path.toFillPolygon();
  const double cx = width() / 2.0;
  double half_width = 0.0;
  for (qsizetype i = 0; i < polygon.size(); ++i) {
    const QPointF a = polygon.at(i);
    const QPointF b = polygon.at((i + 1) % polygon.size());
    if ((a.y() <= y && b.y() >= y) || (b.y() <= y && a.y() >= y)) {
      const double x = qFuzzyCompare(a.y(), b.y()) ? a.x() : a.x() + (y - a.y()) * (b.x() - a.x()) / (b.y() - a.y());
      half_width = qMax(half_width, qAbs(x - cx));
    }
  }
  return half_width;

}

void MiniPlayer::LayoutDrop() {

  if (!drop_active_) return;

  const DropGeometry g = ComputeDropGeometry(size());
  const QPainterPath path = DropPath();
  const int pad = static_cast<int>(kDropPad);

  // The cover in the head.
  int y = pad + kMargin;
  if (cover_label_->isVisibleTo(this)) {
    const int d = cover_label_->width();
    cover_label_->setGeometry(static_cast<int>(g.cx - d / 2.0), static_cast<int>(g.cyh - d / 2.0), d, d);
    y = static_cast<int>(g.cyh + g.rh) + kMargin / 2;
  }

  // The text in the neck, as wide as the neck allows.
  if (text_widget_->isVisibleTo(this)) {
    const int text_height = text_widget_->sizeHint().height();
    const int half_width = qMax(20, static_cast<int>(DropHalfWidthAt(path, y + text_height / 2.0)) - kMargin - 2);
    text_widget_->setMinimumWidth(0);
    text_widget_->setMaximumWidth(QWIDGETSIZE_MAX);
    text_widget_->setGeometry(static_cast<int>(g.cx) - half_width, y, 2 * half_width, text_height);
    y += text_height + kMargin;
  }

  // The analyzer or the lyrics fill the rest of the belly, cut to the outline, the beads lie on top of them.
  const int play_y = height() - pad - kBeadSize - 7;
  const QRect belly_rect(pad, y, width() - 2 * pad, qMax(16, height() - pad - 2 - y));
  const QRegion outline(path.toFillPolygon().toPolygon());
  if (lyrics_widget_->isVisibleTo(this)) {
    lyrics_widget_->setFixedHeight(belly_rect.height());
    lyrics_widget_->setGeometry(belly_rect);
    lyrics_widget_->setMask(outline.translated(-belly_rect.topLeft()));
  }
  analyzer_->setGeometry(belly_rect);
  analyzer_->setMask(outline.translated(-belly_rect.topLeft()));

  // The playback buttons as beads on the edge: back on the left, forward on the right, play and pause at the bottom.
  const double bead_y = g.cyb - g.rby * 0.15;
  const int bead_x = static_cast<int>(DropHalfWidthAt(path, bead_y)) - kBeadSize / 2 - 5;
  previous_button_->move(static_cast<int>(g.cx) - bead_x - kBeadSize / 2, static_cast<int>(bead_y) - kBeadSize / 2);
  next_button_->move(static_cast<int>(g.cx) + bead_x - kBeadSize / 2, static_cast<int>(bead_y) - kBeadSize / 2);
  play_pause_button_->move(static_cast<int>(g.cx) - kBeadSize / 2, play_y);
  for (QToolButton *button : { previous_button_, play_pause_button_, next_button_ }) button->raise();

  // The size grip sits inside the lower right of the belly.
  const QPointF grip(g.cx + g.rb * 0.66, g.cyb + g.rby * 0.66);
  size_grip_->move(static_cast<int>(grip.x()) - size_grip_->width() + 4, static_cast<int>(grip.y()) - size_grip_->height() + 4);
  size_grip_->raise();

  // Clicks beside the drop go to the windows below it, the mask includes the soft edge.
  QBitmap mask(size());
  mask.fill(Qt::color0);
  {
    QPainter p(&mask);
    p.setPen(QPen(Qt::color1, 4.0));
    p.setBrush(Qt::color1);
    p.drawPath(path);
  }
  setMask(mask);
  update();

}

void MiniPlayer::SpinCover() {

  // Only while playing and visible, a paused song keeps the cover where it is.
  if (!drop_active_ || !isVisible() || !cover_label_->isVisible() || !engine_ || engine_->state() != EngineBase::State::Playing) return;

  spin_angle_ += 360.0 * kSpinIntervalMsec / (kSpinSecondsPerTurn * 1000.0);
  if (spin_angle_ >= 360.0) spin_angle_ -= 360.0;
  DrawSpinningCover();

}

void MiniPlayer::DrawSpinningCover() {

  if (cover_round_.isNull()) return;

  // Without a cover the icon stays still, a cover is turned around its middle and gets the hole of a CD.
  if (!spin_cover_ || cover_.isNull()) {
    cover_label_->setPixmap(cover_round_);
    return;
  }

  const QSize pixels = cover_round_.size();
  QPixmap pixmap(pixels);
  pixmap.fill(Qt::transparent);
  QPainter p(&pixmap);
  p.setRenderHint(QPainter::Antialiasing);
  p.setRenderHint(QPainter::SmoothPixmapTransform);
  const QPointF center(pixels.width() / 2.0, pixels.height() / 2.0);
  p.translate(center);
  p.rotate(spin_angle_);
  p.translate(-center);
  QPixmap source = cover_round_;
  source.setDevicePixelRatio(1.0);
  p.drawPixmap(0, 0, source);
  p.resetTransform();

  // The hole lets the background through, also a see-through one, with a light ring around it.
  const double radius = pixels.width() / 2.0;
  p.setCompositionMode(QPainter::CompositionMode_Clear);
  p.setPen(Qt::NoPen);
  p.setBrush(Qt::black);
  p.drawEllipse(center, radius * 0.07, radius * 0.07);
  p.setCompositionMode(QPainter::CompositionMode_SourceOver);
  p.setBrush(Qt::NoBrush);
  p.setPen(QPen(QColor(255, 255, 255, 110), qMax(1.0, radius * 0.02)));
  p.drawEllipse(center, radius * 0.16, radius * 0.16);
  p.setPen(QPen(QColor(0, 0, 0, 90), qMax(1.0, radius * 0.015)));
  p.drawEllipse(center, radius * 0.075, radius * 0.075);
  p.end();

  pixmap.setDevicePixelRatio(cover_round_.devicePixelRatio());
  cover_label_->setPixmap(pixmap);

}
