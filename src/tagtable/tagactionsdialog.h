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

#ifndef TAGACTIONSDIALOG_H
#define TAGACTIONSDIALOG_H

#include <QDialog>
#include <QList>

#include "tagactions.h"
#include "tagtablemodel.h"

class QComboBox;
class QLineEdit;
class QCheckBox;
class QLabel;
class QListWidget;
class QPushButton;
class QDialogButtonBox;

// Edits one action.
class TagActionEditDialog : public QDialog {
  Q_OBJECT

 public:
  explicit TagActionEditDialog(const TagActions::Action &action, QWidget *parent = nullptr);

  TagActions::Action action() const;

 private Q_SLOTS:
  void UpdateWidgets();

 private:
  QComboBox *combobox_type_;
  QComboBox *combobox_field_;
  QLabel *label_search_;
  QLineEdit *lineedit_search_;
  QLabel *label_replace_;
  QLineEdit *lineedit_replace_;
  QCheckBox *checkbox_case_sensitive_;
  QLabel *label_case_mode_;
  QComboBox *combobox_case_mode_;
  QLabel *label_format_;
  QLineEdit *lineedit_format_;
  QLabel *label_hint_;
  QDialogButtonBox *button_box_;
};

// Manages the action groups, and runs the checked groups on the files of the tag table, like the actions of Mp3tag.
class TagActionsDialog : public QDialog {
  Q_OBJECT

 public:
  explicit TagActionsDialog(const TagTableModel *model, const QList<int> &rows, QWidget *parent = nullptr);

  // The changes of the checked groups, in the order of the groups.
  QList<TagTableModel::Change> Changes() const;
  // The names of the checked groups, for the undo text.
  QString CheckedGroupNames() const;

  void accept() override;
  // The changes to the groups are kept also when the groups are not run.
  void reject() override;

 private Q_SLOTS:
  void GroupSelected();
  void NewGroup();
  void RenameGroup();
  void DeleteGroup();
  void AddAction();
  void EditAction();
  void DeleteAction();
  void MoveActionUp();
  void MoveActionDown();
  void UpdatePreview();

 private:
  void FillGroups(const int current);
  void FillActions(const int current);
  int CurrentGroup() const;
  int CurrentAction() const;
  QList<TagActions::Action> CheckedActions() const;

  const TagTableModel *model_;
  const QList<int> rows_;
  QList<TagActions::Group> groups_;

  QListWidget *list_groups_;
  QListWidget *list_actions_;
  QLabel *label_preview_;
  QDialogButtonBox *button_box_;
};

#endif  // TAGACTIONSDIALOG_H
