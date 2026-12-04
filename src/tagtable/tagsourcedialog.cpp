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

#include "tagsourcedialog.h"

#include <algorithm>

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QSplitter>
#include <QComboBox>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QHeaderView>
#include <QCheckBox>
#include <QGroupBox>
#include <QDialogButtonBox>
#include <QImage>
#include <QPixmap>
#include <QSet>
#include <QTime>
#include <QDropEvent>
#include <functional>
#include <limits>

#include "core/settings.h"

using namespace Qt::Literals::StringLiterals;

namespace {

constexpr char kSettingsGroup[] = "TagTableSources";
constexpr int kCoverSize = 140;

QString PrettyLength(const qint64 msec) {
  if (msec <= 0) return QString();
  const qint64 seconds = msec / 1000;
  return u"%1:%2"_s.arg(static_cast<int>(seconds / 60)).arg(static_cast<int>(seconds % 60), 2, 10, QLatin1Char('0'));
}

// A tree where the files can be reordered with drag and drop, after a drop the files are read again in their new order.
class AssignmentTree : public QTreeWidget {
 public:
  explicit AssignmentTree(QWidget *parent) : QTreeWidget(parent) {
    setDragDropMode(QAbstractItemView::InternalMove);
    setDefaultDropAction(Qt::MoveAction);
    setDragEnabled(true);
    setAcceptDrops(true);
    setDropIndicatorShown(true);
  }
  std::function<void()> dropped;

 protected:
  void dropEvent(QDropEvent *e) override {
    // Only moving between items is allowed, not dropping onto an item, which would make it a child.
    if (dropIndicatorPosition() == QAbstractItemView::OnItem) {
      e->ignore();
      return;
    }
    QTreeWidget::dropEvent(e);
    if (dropped) dropped();
  }
};

}  // namespace

TagSourceDialog::TagSourceDialog(QNetworkAccessManager *network, TagTableModel *model, const QList<int> &rows, QWidget *parent)
    : QDialog(parent),
      search_(new TagSourceSearch(network, this)),
      model_(model),
      rows_(rows),
      ordered_rows_(DefaultOrder(model, rows)),
      release_loaded_(false),
      combobox_source_(new QComboBox(this)),
      lineedit_artist_(new QLineEdit(this)),
      lineedit_album_(new QLineEdit(this)),
      button_search_(new QPushButton(tr("Search"), this)),
      label_discogs_token_(new QLabel(tr("Discogs token:"), this)),
      lineedit_discogs_token_(new QLineEdit(this)),
      label_discogs_hint_(new QLabel(tr("A Discogs personal access token is needed, it can be created on discogs.com under Settings - Developers."), this)),
      tree_releases_(new QTreeWidget(this)),
      tree_assignment_(new AssignmentTree(this)),
      checkbox_cover_(new QCheckBox(tr("Apply the cover"), this)),
      checkbox_embed_cover_(new QCheckBox(tr("Embed the cover in the files"), this)),
      checkbox_cover_file_(new QCheckBox(tr("Save the cover as cover file in the album directory"), this)),
      label_cover_(new QLabel(this)),
      label_status_(new QLabel(this)),
      button_box_(new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this)) {

  setWindowTitle(tr("Tag sources"));
  setWindowFlags(windowFlags() | Qt::WindowMaximizeButtonHint);
  resize(1100, 720);

  QVBoxLayout *layout = new QVBoxLayout(this);

  // Search
  QGridLayout *search_layout = new QGridLayout;
  combobox_source_->addItem(TagSourceSearch::SourceName(TagSourceSearch::Source::MusicBrainz), static_cast<int>(TagSourceSearch::Source::MusicBrainz));
  combobox_source_->addItem(TagSourceSearch::SourceName(TagSourceSearch::Source::Discogs), static_cast<int>(TagSourceSearch::Source::Discogs));
  search_layout->addWidget(new QLabel(tr("Source:"), this), 0, 0);
  search_layout->addWidget(combobox_source_, 0, 1);
  search_layout->addWidget(new QLabel(tr("Artist:"), this), 0, 2);
  search_layout->addWidget(lineedit_artist_, 0, 3);
  search_layout->addWidget(new QLabel(tr("Album:"), this), 0, 4);
  search_layout->addWidget(lineedit_album_, 0, 5);
  search_layout->addWidget(button_search_, 0, 6);
  search_layout->addWidget(label_discogs_token_, 1, 0);
  lineedit_discogs_token_->setEchoMode(QLineEdit::PasswordEchoOnEdit);
  search_layout->addWidget(lineedit_discogs_token_, 1, 1, 1, 3);
  label_discogs_hint_->setWordWrap(true);
  search_layout->addWidget(label_discogs_hint_, 1, 4, 1, 3);
  search_layout->setColumnStretch(3, 1);
  search_layout->setColumnStretch(5, 1);
  layout->addLayout(search_layout);

  // Releases and tracks
  tree_releases_->setRootIsDecorated(false);
  tree_releases_->setAlternatingRowColors(true);
  tree_releases_->setHeaderLabels(QStringList() << tr("Release") << tr("Artist") << tr("Year") << tr("Country") << tr("Format") << tr("Tracks") << tr("Label"));
  tree_releases_->header()->setSectionResizeMode(QHeaderView::Interactive);
  tree_releases_->setColumnWidth(0, 260);
  tree_releases_->setColumnWidth(1, 180);

  QWidget *assignment_widget = new QWidget(this);
  QVBoxLayout *assignment_layout = new QVBoxLayout(assignment_widget);
  assignment_layout->setContentsMargins(0, 0, 0, 0);
  tree_assignment_->setRootIsDecorated(false);
  tree_assignment_->setAlternatingRowColors(true);
  tree_assignment_->setHeaderLabels(QStringList() << tr("File") << tr("Track") << tr("Title") << tr("Artist") << tr("Length"));
  tree_assignment_->header()->setSectionResizeMode(QHeaderView::Interactive);
  tree_assignment_->setColumnWidth(0, 300);
  tree_assignment_->setColumnWidth(1, 60);
  tree_assignment_->setColumnWidth(2, 260);
  assignment_layout->addWidget(tree_assignment_);
  QHBoxLayout *order_layout = new QHBoxLayout;
  QPushButton *button_up = new QPushButton(tr("Move up"), this);
  QPushButton *button_down = new QPushButton(tr("Move down"), this);
  QPushButton *button_match_track = new QPushButton(tr("Match by track number"), this);
  QPushButton *button_match_order = new QPushButton(tr("Match in order"), this);
  QPushButton *button_match_duration = new QPushButton(tr("Match by length"), this);
  order_layout->addWidget(button_up);
  order_layout->addWidget(button_down);
  order_layout->addStretch();
  order_layout->addWidget(button_match_track);
  order_layout->addWidget(button_match_order);
  order_layout->addWidget(button_match_duration);
  assignment_layout->addLayout(order_layout);

  QSplitter *splitter = new QSplitter(Qt::Vertical, this);
  splitter->addWidget(tree_releases_);
  splitter->addWidget(assignment_widget);
  splitter->setStretchFactor(0, 1);
  splitter->setStretchFactor(1, 2);
  layout->addWidget(splitter, 1);

  // Fields and cover
  QHBoxLayout *options_layout = new QHBoxLayout;
  QGroupBox *group_fields = new QGroupBox(tr("Fields to apply:"), this);
  QGridLayout *fields_layout = new QGridLayout(group_fields);
  const QStringList fields = {u"title"_s, u"artist"_s, u"album"_s, u"albumartist"_s, u"track"_s, u"disc"_s, u"year"_s, u"genre"_s};
  for (int i = 0; i < fields.count(); ++i) {
    QCheckBox *checkbox = new QCheckBox(TagTableModel::FieldTitle(fields.at(i)), group_fields);
    checkbox->setChecked(true);
    fields_layout->addWidget(checkbox, i / 4, i % 4);
    field_checkboxes_.insert(fields.at(i), checkbox);
  }
  options_layout->addWidget(group_fields, 1);

  QGroupBox *group_cover = new QGroupBox(tr("Cover"), this);
  QHBoxLayout *cover_layout = new QHBoxLayout(group_cover);
  label_cover_->setFixedSize(kCoverSize, kCoverSize);
  label_cover_->setAlignment(Qt::AlignCenter);
  label_cover_->setFrameShape(QFrame::StyledPanel);
  cover_layout->addWidget(label_cover_);
  QVBoxLayout *cover_options_layout = new QVBoxLayout;
  cover_options_layout->addWidget(checkbox_cover_);
  cover_options_layout->addWidget(checkbox_embed_cover_);
  cover_options_layout->addWidget(checkbox_cover_file_);
  cover_options_layout->addStretch();
  cover_layout->addLayout(cover_options_layout);
  options_layout->addWidget(group_cover, 1);
  layout->addLayout(options_layout);

  label_status_->setWordWrap(true);
  layout->addWidget(label_status_);
  button_box_->button(QDialogButtonBox::Ok)->setText(tr("Apply"));
  layout->addWidget(button_box_);

  // Prefill the search with the album artist or artist and the album of the first file.
  if (!rows_.isEmpty()) {
    QString artist = model_->Value(rows_.first(), u"albumartist"_s);
    if (artist.isEmpty()) artist = model_->Value(rows_.first(), u"artist"_s);
    lineedit_artist_->setText(artist);
    lineedit_album_->setText(model_->Value(rows_.first(), u"album"_s));
  }

  QObject::connect(button_search_, &QPushButton::clicked, this, &TagSourceDialog::Search);
  QObject::connect(lineedit_artist_, &QLineEdit::returnPressed, this, &TagSourceDialog::Search);
  QObject::connect(lineedit_album_, &QLineEdit::returnPressed, this, &TagSourceDialog::Search);
  QObject::connect(combobox_source_, &QComboBox::currentIndexChanged, this, &TagSourceDialog::SourceChanged);
  QObject::connect(tree_releases_, &QTreeWidget::itemSelectionChanged, this, &TagSourceDialog::ReleaseSelected);
  QObject::connect(search_, &TagSourceSearch::ReleasesFound, this, &TagSourceDialog::ReleasesFound);
  QObject::connect(search_, &TagSourceSearch::ReleaseLoaded, this, &TagSourceDialog::ReleaseLoaded);
  QObject::connect(search_, &TagSourceSearch::CoverLoaded, this, &TagSourceDialog::CoverLoaded);
  QObject::connect(button_up, &QPushButton::clicked, this, &TagSourceDialog::MoveUp);
  QObject::connect(button_down, &QPushButton::clicked, this, &TagSourceDialog::MoveDown);
  QObject::connect(button_match_track, &QPushButton::clicked, this, &TagSourceDialog::MatchByTrackNumber);
  QObject::connect(button_match_order, &QPushButton::clicked, this, &TagSourceDialog::MatchInOrder);
  QObject::connect(button_match_duration, &QPushButton::clicked, this, &TagSourceDialog::MatchByDuration);
  static_cast<AssignmentTree*>(tree_assignment_)->dropped = [this]() { AssignmentDropped(); };
  tree_assignment_->setToolTip(tr("Drag the files to change which track they get."));
  QObject::connect(checkbox_cover_, &QCheckBox::toggled, checkbox_embed_cover_, &QCheckBox::setEnabled);
  QObject::connect(checkbox_cover_, &QCheckBox::toggled, checkbox_cover_file_, &QCheckBox::setEnabled);
  QObject::connect(button_box_, &QDialogButtonBox::accepted, this, &TagSourceDialog::accept);
  QObject::connect(button_box_, &QDialogButtonBox::rejected, this, &TagSourceDialog::reject);

  LoadSettings();
  SourceChanged();
  UpdateAssignment();

}

TagSourceDialog::~TagSourceDialog() {
  search_->CancelAll();
}

void TagSourceDialog::LoadSettings() {

  Settings s;
  s.beginGroup(QLatin1String(kSettingsGroup));
  const int source_index = combobox_source_->findData(s.value("source", static_cast<int>(TagSourceSearch::Source::MusicBrainz)).toInt());
  if (source_index >= 0) combobox_source_->setCurrentIndex(source_index);
  lineedit_discogs_token_->setText(s.value("discogs_token").toString());
  if (s.contains("fields")) {
    const QStringList fields = s.value("fields").toStringList();
    for (auto it = field_checkboxes_.constBegin(); it != field_checkboxes_.constEnd(); ++it) {
      it.value()->setChecked(fields.contains(it.key()));
    }
  }
  checkbox_cover_->setChecked(s.value("cover", true).toBool());
  checkbox_embed_cover_->setChecked(s.value("embed_cover", true).toBool());
  checkbox_cover_file_->setChecked(s.value("cover_file", false).toBool());
  if (s.contains("geometry")) restoreGeometry(s.value("geometry").toByteArray());
  s.endGroup();

  checkbox_embed_cover_->setEnabled(checkbox_cover_->isChecked());
  checkbox_cover_file_->setEnabled(checkbox_cover_->isChecked());

}

void TagSourceDialog::SaveSettings() {

  Settings s;
  s.beginGroup(QLatin1String(kSettingsGroup));
  s.setValue("source", combobox_source_->currentData().toInt());
  s.setValue("discogs_token", lineedit_discogs_token_->text().trimmed());
  s.setValue("fields", SelectedFields());
  s.setValue("cover", checkbox_cover_->isChecked());
  s.setValue("embed_cover", checkbox_embed_cover_->isChecked());
  s.setValue("cover_file", checkbox_cover_file_->isChecked());
  s.setValue("geometry", saveGeometry());
  s.endGroup();

}

TagSourceSearch::Source TagSourceDialog::CurrentSource() const {
  return static_cast<TagSourceSearch::Source>(combobox_source_->currentData().toInt());
}

QStringList TagSourceDialog::SelectedFields() const {

  QStringList fields;
  for (auto it = field_checkboxes_.constBegin(); it != field_checkboxes_.constEnd(); ++it) {
    if (it.value()->isChecked()) fields << it.key();
  }
  return fields;

}

void TagSourceDialog::SourceChanged() {

  const bool discogs = CurrentSource() == TagSourceSearch::Source::Discogs;
  label_discogs_token_->setVisible(discogs);
  lineedit_discogs_token_->setVisible(discogs);
  label_discogs_hint_->setVisible(discogs);

}

void TagSourceDialog::Search() {

  const QString artist = lineedit_artist_->text().trimmed();
  const QString album = lineedit_album_->text().trimmed();
  if (artist.isEmpty() && album.isEmpty()) {
    label_status_->setText(tr("Enter an artist or an album."));
    return;
  }

  if (CurrentSource() == TagSourceSearch::Source::Discogs && lineedit_discogs_token_->text().trimmed().isEmpty()) {
    label_status_->setText(tr("A Discogs personal access token is needed, it can be created on discogs.com under Settings - Developers."));
    lineedit_discogs_token_->setFocus();
    return;
  }

  search_->set_discogs_token(lineedit_discogs_token_->text().trimmed());
  tree_releases_->clear();
  releases_.clear();
  release_ = TagSourceSearch::Release();
  release_loaded_ = false;
  cover_data_.clear();
  label_cover_->clear();
  UpdateAssignment();
  button_search_->setEnabled(false);
  label_status_->setText(tr("Searching..."));

  search_->SearchReleases(CurrentSource(), artist, album);

}

void TagSourceDialog::ReleasesFound(const TagSourceSearch::ReleaseList &releases, const QString &error) {

  button_search_->setEnabled(true);
  releases_ = releases;

  if (!error.isEmpty()) {
    label_status_->setText(tr("Search failed: %1").arg(error));
    return;
  }
  if (releases.isEmpty()) {
    label_status_->setText(tr("No releases found."));
    return;
  }

  for (int i = 0; i < releases.count(); ++i) {
    const TagSourceSearch::Release &release = releases.at(i);
    QTreeWidgetItem *item = new QTreeWidgetItem(tree_releases_);
    item->setText(0, release.title);
    item->setText(1, release.artist);
    item->setText(2, release.year > 0 ? QString::number(release.year) : QString());
    item->setText(3, release.country);
    item->setText(4, release.format);
    item->setText(5, release.track_count > 0 ? QString::number(release.track_count) : QString());
    item->setText(6, release.label);
    item->setData(0, Qt::UserRole, i);
  }
  label_status_->setText(tr("%1 releases found.").arg(releases.count()));
  tree_releases_->setCurrentItem(tree_releases_->topLevelItem(0));

}

void TagSourceDialog::ReleaseSelected() {

  QTreeWidgetItem *item = tree_releases_->currentItem();
  if (!item) return;
  const int i = item->data(0, Qt::UserRole).toInt();
  if (i < 0 || i >= releases_.count()) return;

  release_ = releases_.at(i);
  release_loaded_ = false;
  cover_data_.clear();
  cover_mimetype_.clear();
  label_cover_->clear();
  UpdateAssignment();
  label_status_->setText(tr("Loading the tracks..."));
  search_->LoadRelease(release_);

}

void TagSourceDialog::ReleaseLoaded(const TagSourceSearch::Release &release, const QString &error) {

  if (!error.isEmpty()) {
    label_status_->setText(tr("Search failed: %1").arg(error));
    return;
  }

  release_ = release;
  release_loaded_ = true;
  UpdateAssignment();

  if (release.cover_url.isValid() && !release.cover_url.isEmpty()) {
    label_cover_->setText(tr("Loading the cover..."));
    search_->LoadCover(release.cover_url);
  }
  else {
    label_cover_->setText(tr("No cover"));
  }

}

void TagSourceDialog::CoverLoaded(const QUrl &url, const QByteArray &image_data, const QString &mimetype, const QString &error) {

  if (url != release_.cover_url) return;

  QImage image;
  if (error.isEmpty()) image.loadFromData(image_data);
  if (image.isNull()) {
    cover_data_.clear();
    label_cover_->setText(tr("No cover"));
    return;
  }
  cover_data_ = image_data;
  cover_mimetype_ = mimetype;
  label_cover_->setPixmap(QPixmap::fromImage(image.scaled(kCoverSize, kCoverSize, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
  label_cover_->setToolTip(u"%1 x %2"_s.arg(image.width()).arg(image.height()));

}

QList<int> TagSourceDialog::DefaultOrder(const TagTableModel *model, const QList<int> &rows) {

  QList<int> ordered = rows;

  // Use the track numbers when all files have one and they are unique.
  QSet<QPair<int, int>> positions;
  bool unique = true;
  for (const int row : rows) {
    const Song &song = model->entry(row).current;
    const QPair<int, int> position(std::max(song.disc(), 1), song.track());
    if (song.track() <= 0 || positions.contains(position)) {
      unique = false;
      break;
    }
    positions << position;
  }

  if (unique) {
    std::stable_sort(ordered.begin(), ordered.end(), [model](const int a, const int b) {
      const Song &song_a = model->entry(a).current;
      const Song &song_b = model->entry(b).current;
      return std::make_pair(std::max(song_a.disc(), 1), song_a.track()) < std::make_pair(std::max(song_b.disc(), 1), song_b.track());
    });
  }
  else {
    std::stable_sort(ordered.begin(), ordered.end(), [model](const int a, const int b) {
      return model->entry(a).current.url().toLocalFile().compare(model->entry(b).current.url().toLocalFile(), Qt::CaseInsensitive) < 0;
    });
  }

  return ordered;

}

QList<TagTableModel::Change> TagSourceDialog::ChangesForRelease(const TagSourceSearch::Release &release, const QList<int> &ordered_rows, const QStringList &fields) {

  QList<TagTableModel::Change> changes;
  for (int i = 0; i < ordered_rows.count() && i < release.tracks.count(); ++i) {
    const int row = ordered_rows.at(i);
    const TagSourceSearch::Track &track = release.tracks.at(i);
    const auto add = [&](const QString &field, const QString &value) {
      if (fields.contains(field)) changes << TagTableModel::Change{row, field, value};
    };
    add(u"title"_s, track.title);
    add(u"artist"_s, track.artist);
    add(u"album"_s, release.title);
    add(u"albumartist"_s, release.artist);
    add(u"track"_s, track.track > 0 ? QString::number(track.track) : QString());
    // The disc number is only set for releases with several discs.
    if (release.disc_count > 1) add(u"disc"_s, track.disc > 0 ? QString::number(track.disc) : QString());
    if (release.year > 0) add(u"year"_s, QString::number(release.year));
    if (!release.genre.isEmpty()) add(u"genre"_s, release.genre);
  }
  return changes;

}

QList<TagTableModel::Change> TagSourceDialog::Changes() const {

  if (!release_loaded_) return QList<TagTableModel::Change>();
  return ChangesForRelease(release_, ordered_rows_, SelectedFields());

}

void TagSourceDialog::UpdateAssignment() {

  const int current = tree_assignment_->currentItem() ? tree_assignment_->indexOfTopLevelItem(tree_assignment_->currentItem()) : -1;
  tree_assignment_->clear();

  const int count = std::max(static_cast<int>(ordered_rows_.count()), release_loaded_ ? static_cast<int>(release_.tracks.count()) : 0);
  for (int i = 0; i < count; ++i) {
    QTreeWidgetItem *item = new QTreeWidgetItem(tree_assignment_);
    item->setData(0, Qt::UserRole, -1);
    item->setFlags((item->flags() | Qt::ItemIsDropEnabled) & ~Qt::ItemIsDragEnabled);
    if (i < ordered_rows_.count()) {
      const int row = ordered_rows_.at(i);
      item->setText(0, model_->Value(row, u"filename"_s) + u'.' + TagTableModel::Extension(model_->entry(row).current));
      item->setData(0, Qt::UserRole, row);
      item->setFlags(item->flags() | Qt::ItemIsDragEnabled);
    }
    if (release_loaded_ && i < release_.tracks.count()) {
      const TagSourceSearch::Track &track = release_.tracks.at(i);
      item->setText(1, release_.disc_count > 1 ? u"%1-%2"_s.arg(track.disc).arg(track.track) : QString::number(track.track));
      item->setText(2, track.title);
      item->setText(3, track.artist);
      item->setText(4, PrettyLength(track.length_msec));
    }
  }
  if (current >= 0 && current < tree_assignment_->topLevelItemCount()) {
    tree_assignment_->setCurrentItem(tree_assignment_->topLevelItem(current));
  }

  if (release_loaded_) {
    QString status = tr("%1 files, %2 tracks.").arg(ordered_rows_.count()).arg(release_.tracks.count());
    if (release_.tracks.count() < ordered_rows_.count()) {
      status += u' ' + tr("The release has fewer tracks than files are selected, the files without a track are not changed.");
    }
    label_status_->setText(status);
  }
  button_box_->button(QDialogButtonBox::Ok)->setEnabled(release_loaded_);

}

void TagSourceDialog::MoveUp() {

  QTreeWidgetItem *item = tree_assignment_->currentItem();
  if (!item) return;
  const int i = tree_assignment_->indexOfTopLevelItem(item);
  if (i <= 0 || i >= ordered_rows_.count()) return;
  ordered_rows_.swapItemsAt(i, i - 1);
  UpdateAssignment();
  tree_assignment_->setCurrentItem(tree_assignment_->topLevelItem(i - 1));

}

void TagSourceDialog::MoveDown() {

  QTreeWidgetItem *item = tree_assignment_->currentItem();
  if (!item) return;
  const int i = tree_assignment_->indexOfTopLevelItem(item);
  if (i < 0 || i + 1 >= ordered_rows_.count()) return;
  ordered_rows_.swapItemsAt(i, i + 1);
  UpdateAssignment();
  tree_assignment_->setCurrentItem(tree_assignment_->topLevelItem(i + 1));

}

void TagSourceDialog::MatchByTrackNumber() {

  ordered_rows_ = rows_;
  std::stable_sort(ordered_rows_.begin(), ordered_rows_.end(), [this](const int a, const int b) {
    const Song &song_a = model_->entry(a).current;
    const Song &song_b = model_->entry(b).current;
    const int track_a = song_a.track() > 0 ? song_a.track() : std::numeric_limits<int>::max();
    const int track_b = song_b.track() > 0 ? song_b.track() : std::numeric_limits<int>::max();
    return std::make_pair(std::max(song_a.disc(), 1), track_a) < std::make_pair(std::max(song_b.disc(), 1), track_b);
  });
  UpdateAssignment();

}

void TagSourceDialog::MatchInOrder() {

  ordered_rows_ = rows_;
  std::stable_sort(ordered_rows_.begin(), ordered_rows_.end(), [this](const int a, const int b) {
    return model_->entry(a).current.url().toLocalFile().compare(model_->entry(b).current.url().toLocalFile(), Qt::CaseInsensitive) < 0;
  });
  UpdateAssignment();

}

void TagSourceDialog::AssignmentDropped() {

  // The items were moved, the files are taken in their new order, the tracks stay in the order of the release.
  QList<int> ordered;
  for (int i = 0; i < tree_assignment_->topLevelItemCount(); ++i) {
    const int row = tree_assignment_->topLevelItem(i)->data(0, Qt::UserRole).toInt();
    if (row >= 0 && !ordered.contains(row)) ordered << row;
  }
  // A dropped item could end up as a child, its row is not lost.
  for (const int row : std::as_const(ordered_rows_)) {
    if (!ordered.contains(row)) ordered << row;
  }
  ordered_rows_ = ordered;
  UpdateAssignment();

}

QList<int> TagSourceDialog::OrderByDuration(const TagTableModel *model, const QList<int> &rows, const TagSourceSearch::Release &release) {

  QList<int> remaining = rows;
  QList<int> ordered;
  for (const TagSourceSearch::Track &track : release.tracks) {
    if (remaining.isEmpty()) break;
    qsizetype best = 0;
    qint64 best_difference = std::numeric_limits<qint64>::max();
    for (qsizetype i = 0; i < remaining.count(); ++i) {
      const qint64 length_msec = model->entry(remaining.at(i)).current.length_nanosec() / 1000000;
      const qint64 difference = track.length_msec > 0 && length_msec > 0 ? std::abs(length_msec - track.length_msec) : std::numeric_limits<qint64>::max() - 1;
      if (difference < best_difference) {
        best_difference = difference;
        best = i;
      }
    }
    ordered << remaining.takeAt(best);
  }
  ordered << remaining;
  return ordered;

}

void TagSourceDialog::MatchByDuration() {

  if (!release_loaded_) return;
  ordered_rows_ = OrderByDuration(model_, rows_, release_);
  UpdateAssignment();

}

bool TagSourceDialog::apply_cover() const {
  return checkbox_cover_->isChecked() && !cover_data_.isEmpty() && (checkbox_embed_cover_->isChecked() || checkbox_cover_file_->isChecked());
}

bool TagSourceDialog::embed_cover() const {
  return apply_cover() && checkbox_embed_cover_->isChecked();
}

bool TagSourceDialog::save_cover_file() const {
  return apply_cover() && checkbox_cover_file_->isChecked();
}

void TagSourceDialog::accept() {

  SaveSettings();
  QDialog::accept();

}
