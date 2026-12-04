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

#include "tagtableeditor.h"

#include <memory>
#include <algorithm>

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTableView>
#include <QHeaderView>
#include <QSortFilterProxyModel>
#include <QItemSelectionModel>
#include <QLabel>
#include <QPushButton>
#include <QToolBar>
#include <QToolButton>
#include <QAction>
#include <QMenu>
#include <QMessageBox>
#include <QUndoStack>
#include "core/settings.h"
#include <QCloseEvent>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QKeySequence>
#include <QSet>

#include "core/logging.h"
#include "core/iconloader.h"
#include "tagreader/tagreaderclient.h"
#include "tagreader/tagreaderreply.h"
#include "tagreader/tagreaderresult.h"
#include "collection/collectionbackend.h"
#include "tagtablemodel.h"

using namespace Qt::Literals::StringLiterals;
using std::make_shared;

namespace {

constexpr char kSettingsGroup[] = "TagTableEditor";

}  // namespace

TagTableEditor::TagTableEditor(const SharedPtr<TagReaderClient> tagreader_client, const SharedPtr<CollectionBackend> collection_backend, QWidget *parent)
    : QDialog(parent),
      tagreader_client_(tagreader_client),
      collection_backend_(collection_backend),
      model_(new TagTableModel(this)),
      proxy_(new QSortFilterProxyModel(this)),
      table_(new QTableView(this)),
      toolbar_(new QToolBar(this)),
      action_save_(nullptr),
      action_undo_(nullptr),
      action_redo_(nullptr),
      label_status_(new QLabel(this)),
      save_pending_(0) {

  setWindowTitle(tr("Tag table"));
  setWindowFlags(windowFlags() | Qt::WindowMaximizeButtonHint | Qt::WindowMinimizeButtonHint);
  resize(1200, 720);

  QVBoxLayout *layout = new QVBoxLayout(this);
  layout->setContentsMargins(6, 6, 6, 6);

  // Toolbar
  toolbar_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  action_save_ = toolbar_->addAction(IconLoader::Load(u"document-save"_s), tr("Save"), this, &TagTableEditor::Save);
  action_save_->setShortcut(QKeySequence::Save);
  action_undo_ = model_->undo_stack()->createUndoAction(this, tr("Undo"));
  action_undo_->setIcon(IconLoader::Load(u"edit-undo"_s));
  action_undo_->setShortcut(QKeySequence::Undo);
  toolbar_->addAction(action_undo_);
  action_redo_ = model_->undo_stack()->createRedoAction(this, tr("Redo"));
  action_redo_->setIcon(IconLoader::Load(u"edit-redo"_s));
  action_redo_->setShortcut(QKeySequence::Redo);
  toolbar_->addAction(action_redo_);
  QAction *action_reload = toolbar_->addAction(IconLoader::Load(u"view-refresh"_s), tr("Reload"), this, &TagTableEditor::Reload);
  action_reload->setShortcut(QKeySequence::Refresh);
  toolbar_->addSeparator();

  toolbar_->addSeparator();

  QToolButton *button_columns = new QToolButton(this);
  button_columns->setText(tr("Columns"));
  button_columns->setToolButtonStyle(Qt::ToolButtonTextOnly);
  button_columns->setPopupMode(QToolButton::InstantPopup);
  QMenu *menu_columns = new QMenu(this);
  for (int column = 0; column < TagTableModel::ColumnCount; ++column) {
    QAction *action = menu_columns->addAction(TagTableModel::FieldTitle(TagTableModel::FieldForColumn(column)));
    action->setCheckable(true);
    action->setChecked(true);
    QObject::connect(action, &QAction::toggled, this, [this, column](const bool checked) { table_->setColumnHidden(column, !checked); });
  }
  QObject::connect(menu_columns, &QMenu::aboutToShow, this, [this, menu_columns]() {
    const QList<QAction*> actions = menu_columns->actions();
    for (int column = 0; column < actions.count(); ++column) {
      actions.at(column)->setChecked(!table_->isColumnHidden(column));
    }
  });
  button_columns->setMenu(menu_columns);
  toolbar_->addWidget(button_columns);
  layout->addWidget(toolbar_);

  // Table
  proxy_->setSourceModel(model_);
  proxy_->setSortRole(Qt::EditRole);
  proxy_->setSortCaseSensitivity(Qt::CaseInsensitive);
  table_->setModel(proxy_);
  table_->setSortingEnabled(true);
  table_->sortByColumn(-1, Qt::AscendingOrder);
  table_->setSelectionBehavior(QAbstractItemView::SelectRows);
  table_->setSelectionMode(QAbstractItemView::ExtendedSelection);
  table_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::SelectedClicked);
  table_->setAlternatingRowColors(true);
  table_->setWordWrap(false);
  table_->verticalHeader()->setDefaultSectionSize(table_->fontMetrics().height() + 6);
  table_->horizontalHeader()->setSectionsMovable(true);
  table_->horizontalHeader()->setStretchLastSection(true);

  layout->addWidget(table_, 1);

  QHBoxLayout *bottom = new QHBoxLayout;
  bottom->addWidget(label_status_, 1);
  QPushButton *button_close = new QPushButton(tr("Close"), this);
  QObject::connect(button_close, &QPushButton::clicked, this, &TagTableEditor::reject);
  bottom->addWidget(button_close);
  layout->addLayout(bottom);

  QObject::connect(table_->selectionModel(), &QItemSelectionModel::selectionChanged, this, &TagTableEditor::UpdateStatus);
  QObject::connect(model_, &TagTableModel::dataChanged, this, &TagTableEditor::UpdateStatus);
  QObject::connect(model_, &TagTableModel::modelReset, this, &TagTableEditor::UpdateStatus);

  LoadSettings();
  UpdateStatus();

}

TagTableEditor::~TagTableEditor() {
  SaveSettings();
}

void TagTableEditor::LoadSettings() {

  Settings s;
  s.beginGroup(QLatin1String(kSettingsGroup));
  if (s.contains("geometry")) restoreGeometry(s.value("geometry").toByteArray());
  if (s.contains("table_state")) table_->horizontalHeader()->restoreState(s.value("table_state").toByteArray());
  s.endGroup();

}

void TagTableEditor::SaveSettings() {

  Settings s;
  s.beginGroup(QLatin1String(kSettingsGroup));
  s.setValue("geometry", saveGeometry());
  s.setValue("table_state", table_->horizontalHeader()->saveState());
  s.endGroup();

}

bool TagTableEditor::IsSupported(const Song &song) {
  return song.IsEditable() && song.url().isLocalFile() && !song.has_cue() && !song.is_stream();
}

bool TagTableEditor::SetSongs(const SongList &songs) {

  if (save_pending_ > 0) return false;
  if (!MaybeSave(tr("The tag table has unsaved changes. Save them before opening other files?"))) return false;

  SongList supported;
  QSet<QString> filenames;
  for (const Song &song : songs) {
    if (!IsSupported(song)) continue;
    const QString filename = song.url().toLocalFile();
    if (filenames.contains(filename)) continue;
    filenames << filename;
    supported << ReloadSong(song);
  }

  model_->SetSongs(supported);
  table_->resizeColumnsToContents();
  for (int column = 0; column < TagTableModel::ColumnCount; ++column) {
    if (table_->columnWidth(column) > 320) table_->setColumnWidth(column, 320);
  }
  if (model_->rowCount() > 0) table_->selectRow(0);
  UpdateStatus();

  return true;

}

Song TagTableEditor::ReloadSong(const Song &song) const {

  Song copy(song);
  const TagReaderResult result = tagreader_client_->ReadFileBlocking(copy.url().toLocalFile(), &copy);
  if (!result.success() || !copy.is_valid()) {
    qLog(Warning) << "Could not reload" << song.url().toLocalFile() << result.error_string();
    return song;
  }
  copy.MergeUserSetData(song, false, false);
  // Lyrics which are not stored in the tags are only in the song from the collection.
  if (song.lyrics_storage_type() == Song::StorageType::Database) {
    copy.set_lyrics(song.lyrics());
    copy.set_lyrics_storage_type(song.lyrics_storage_type());
  }
  if (song.synced_lyrics_storage_type() == Song::StorageType::Database || (song.synced_lyrics_storage_type() == Song::StorageType::File && !song.synced_lyrics().isEmpty())) {
    copy.set_synced_lyrics(song.synced_lyrics());
    copy.set_synced_lyrics_storage_type(song.synced_lyrics_storage_type());
  }
  return copy;

}

void TagTableEditor::UpdateStatus() {

  const int modified = model_->ModifiedCount();
  QString status = tr("%n file(s)", "", model_->rowCount());
  const int selected = static_cast<int>(table_->selectionModel()->selectedRows().count());
  if (selected > 0) status += u", "_s + tr("%n selected", "", selected);
  if (modified > 0) status += u", "_s + tr("%n modified, not saved yet", "", modified);
  label_status_->setText(status);
  action_save_->setEnabled(modified > 0 && save_pending_ == 0);
  setWindowTitle(modified > 0 ? tr("Tag table") + u" *"_s : tr("Tag table"));

}

bool TagTableEditor::MaybeSave(const QString &question) {

  if (!model_->HasChanges()) return true;

  const QMessageBox::StandardButton button = QMessageBox::question(this, tr("Tag table"), question, QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
  if (button == QMessageBox::Cancel) return false;
  if (button == QMessageBox::Discard) {
    // Revert the changes, the files are not changed.
    while (model_->undo_stack()->canUndo()) model_->undo_stack()->undo();
    model_->undo_stack()->clear();
    return true;
  }

  Save();
  // Saving the tags is asynchronous, the action continues when it's finished, the user can start it again.
  return false;

}

void TagTableEditor::ReloadRows(const QList<int> &rows) {

  for (const int row : rows) {
    model_->ResetRow(row, ReloadSong(model_->entry(row).original));
  }
  model_->undo_stack()->clear();
  UpdateStatus();

}

void TagTableEditor::Reload() {

  if (model_->HasChanges()) {
    if (QMessageBox::question(this, tr("Tag table"), tr("Discard the unsaved changes and read the files again?"), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
  }
  QList<int> rows;
  for (int row = 0; row < model_->rowCount(); ++row) rows << row;
  ReloadRows(rows);

}

void TagTableEditor::Save() {

  if (save_pending_ > 0) return;

  if (!model_->HasChanges()) return;

  save_errors_.clear();
  saved_old_urls_.clear();
  saved_songs_.clear();
  saved_collection_songs_.clear();

  QStringList tag_fields = TagTableModel::EditableFields();
  tag_fields.removeAll(u"filename"_s);

  // Check the new file names first, so a rename which would fail is found before anything is written.
  QSet<QString> new_paths;
  for (int row = 0; row < model_->rowCount(); ++row) {
    const TagTableModel::Entry &e = model_->entry(row);
    if (e.new_basename.isEmpty()) continue;
    const QFileInfo fileinfo(e.original.url().toLocalFile());
    const QString new_path = fileinfo.dir().filePath(e.new_basename + u'.' + fileinfo.suffix());
    // A file is only renamed within its directory.
    if (QFileInfo(new_path).absolutePath() != fileinfo.absolutePath()) {
      QMessageBox::warning(this, tr("Tag table"), tr("The file %1 can't be renamed to %2, the name is not valid.").arg(fileinfo.fileName(), e.new_basename));
      return;
    }
    if ((QFile::exists(new_path) && QFileInfo(new_path).canonicalFilePath() != fileinfo.canonicalFilePath()) || new_paths.contains(new_path)) {
      QMessageBox::warning(this, tr("Tag table"), tr("The file %1 can't be renamed to %2, the file exists already.").arg(fileinfo.fileName(), QFileInfo(new_path).fileName()));
      return;
    }
    new_paths << new_path;
  }

  struct SaveItem {
    int row;
    QStringList changed_fields;
  };
  QList<SaveItem> items;
  for (int row = 0; row < model_->rowCount(); ++row) {
    if (!model_->IsModified(row)) continue;
    QStringList changed_fields;
    for (const QString &field : std::as_const(tag_fields)) {
      if (model_->IsFieldModified(row, field)) changed_fields << field;
    }
    items << SaveItem{row, changed_fields};
  }

  table_->setEnabled(false);
  save_pending_ = static_cast<int>(items.count());
  UpdateStatus();

  for (const SaveItem &item : std::as_const(items)) {
    const int row = item.row;
    const TagTableModel::Entry e = model_->entry(row);
    const QString filename = e.original.url().toLocalFile();

    // Renames the file after the tags were written, and updates the row.
    const auto finish = [this, row](const bool tags_success, const QString &error) {
      TagTableModel::Entry entry = model_->entry(row);
      const QUrl old_url = entry.original.url();
      Song song = entry.original;
      if (!tags_success) {
        save_errors_ << tr("Could not write metadata to %1: %2").arg(old_url.toLocalFile(), error);
      }
      else {
        if (!entry.new_basename.isEmpty()) {
          const QFileInfo fileinfo(old_url.toLocalFile());
          const QString new_path = fileinfo.dir().filePath(entry.new_basename + u'.' + fileinfo.suffix());
          if (QFile::rename(fileinfo.filePath(), new_path)) {
            song.set_url(QUrl::fromLocalFile(new_path));
            song.set_basefilename(QFileInfo(new_path).fileName());
          }
          else {
            save_errors_ << tr("Could not rename %1 to %2").arg(fileinfo.fileName(), QFileInfo(new_path).fileName());
          }
        }
        song = ReloadSong(song);
        model_->ResetRow(row, song);
        saved_old_urls_ << old_url;
        saved_songs_ << song;
        if (song.is_local_collection_song()) saved_collection_songs_ << song;
      }
      --save_pending_;
      if (save_pending_ <= 0) SaveFinished();
    };

    if (item.changed_fields.isEmpty()) {
      // Only renamed.
      finish(true, QString());
      continue;
    }

    // Only the changed fields are written, the other tags are kept as they are in the file.
    const Song current = e.current;
    const QStringList changed_fields = item.changed_fields;
    TagReaderReplyPtr reply = tagreader_client_->UpdateFileAsync(filename, [current, changed_fields](Song *song) {
      for (const QString &field : changed_fields) {
        TagTableModel::SetFieldValue(song, field, TagTableModel::FieldValue(current, field));
      }
      return true;
    });
    SharedPtr<QMetaObject::Connection> connection = make_shared<QMetaObject::Connection>();
    *connection = QObject::connect(&*reply, &TagReaderReply::Finished, this, [reply, finish, connection]() {
      finish(reply->success(), reply->error());
      QObject::disconnect(*connection);
    }, Qt::QueuedConnection);
  }

}

void TagTableEditor::SaveFinished() {

  save_pending_ = 0;
  table_->setEnabled(true);

  if (!saved_collection_songs_.isEmpty()) {
    collection_backend_->AddOrUpdateSongsAsync(saved_collection_songs_);
  }
  if (!saved_songs_.isEmpty()) {
    Q_EMIT SongsSaved(saved_old_urls_, saved_songs_);
  }

  // The rows which failed keep their changes, the undo history refers to the saved rows too, so it's cleared.
  if (save_errors_.isEmpty()) {
    model_->undo_stack()->clear();
  }
  else {
    model_->undo_stack()->setClean();
    QMessageBox::warning(this, tr("Tag table"), save_errors_.join(u"\n"_s));
  }

  saved_old_urls_.clear();
  saved_songs_.clear();
  saved_collection_songs_.clear();

  UpdateStatus();

}

void TagTableEditor::reject() {

  if (save_pending_ > 0) return;
  if (model_->HasChanges()) {
    const QMessageBox::StandardButton button = QMessageBox::question(this, tr("Tag table"), tr("The tag table has unsaved changes. Discard them?"), QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);
    if (button != QMessageBox::Discard) return;
  }
  model_->SetSongs(SongList());
  SaveSettings();
  QDialog::reject();

}

void TagTableEditor::closeEvent(QCloseEvent *e) {

  if (save_pending_ > 0 || model_->HasChanges()) {
    e->ignore();
    reject();
    return;
  }
  QDialog::closeEvent(e);

}
