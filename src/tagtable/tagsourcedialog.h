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

#ifndef TAGSOURCEDIALOG_H
#define TAGSOURCEDIALOG_H

#include <QDialog>
#include <QList>
#include <QMap>
#include <QString>
#include <QByteArray>

#include "tagtablemodel.h"
#include "tagsourcesearch.h"

class QNetworkAccessManager;
class QComboBox;
class QLineEdit;
class QLabel;
class QPushButton;
class QTreeWidget;
class QCheckBox;
class QDialogButtonBox;

// Searches a release at MusicBrainz or Discogs for the selected files of the tag table, assigns the tracks of the release to the files,
// and returns the tags to apply, and the cover.
class TagSourceDialog : public QDialog {
  Q_OBJECT

 public:
  explicit TagSourceDialog(QNetworkAccessManager *network, TagTableModel *model, const QList<int> &rows, QWidget *parent = nullptr);
  ~TagSourceDialog() override;

  // The tags of the assigned tracks for the selected fields.
  QList<TagTableModel::Change> Changes() const;

  bool apply_cover() const;
  bool embed_cover() const;
  bool save_cover_file() const;
  QByteArray cover_data() const { return cover_data_; }
  QString cover_mimetype() const { return cover_mimetype_; }

  // Sorts the rows by disc and track number of the files, or by file name when they have no unique track numbers.
  static QList<int> DefaultOrder(const TagTableModel *model, const QList<int> &rows);
  // Assigns each track the file with the closest length, the files are returned in the order of the tracks, the files without a track at the end.
  static QList<int> OrderByDuration(const TagTableModel *model, const QList<int> &rows, const TagSourceSearch::Release &release);
  // The tags for the rows in the given order, the first row gets the first track of the release, and so on.
  static QList<TagTableModel::Change> ChangesForRelease(const TagSourceSearch::Release &release, const QList<int> &ordered_rows, const QStringList &fields);

  void accept() override;

 private Q_SLOTS:
  void Search();
  void SourceChanged();
  void ReleasesFound(const TagSourceSearch::ReleaseList &releases, const QString &error);
  void ReleaseSelected();
  void ReleaseLoaded(const TagSourceSearch::Release &release, const QString &error);
  void CoverLoaded(const QUrl &url, const QByteArray &image_data, const QString &mimetype, const QString &error);
  void MoveUp();
  void MoveDown();
  void MatchByTrackNumber();
  void MatchInOrder();
  void MatchByDuration();
  void UpdateAssignment();
  void AssignmentDropped();

 private:
  TagSourceSearch::Source CurrentSource() const;
  QStringList SelectedFields() const;
  void LoadSettings();
  void SaveSettings();

  TagSourceSearch *search_;
  TagTableModel *model_;
  const QList<int> rows_;
  QList<int> ordered_rows_;
  TagSourceSearch::ReleaseList releases_;
  TagSourceSearch::Release release_;
  bool release_loaded_;
  QByteArray cover_data_;
  QString cover_mimetype_;

  QComboBox *combobox_source_;
  QLineEdit *lineedit_artist_;
  QLineEdit *lineedit_album_;
  QPushButton *button_search_;
  QLabel *label_discogs_token_;
  QLineEdit *lineedit_discogs_token_;
  QLabel *label_discogs_hint_;
  QTreeWidget *tree_releases_;
  QTreeWidget *tree_assignment_;
  QMap<QString, QCheckBox*> field_checkboxes_;
  QCheckBox *checkbox_cover_;
  QCheckBox *checkbox_embed_cover_;
  QCheckBox *checkbox_cover_file_;
  QLabel *label_cover_;
  QLabel *label_status_;
  QDialogButtonBox *button_box_;
};

#endif  // TAGSOURCEDIALOG_H
