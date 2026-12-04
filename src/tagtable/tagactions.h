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

#ifndef TAGACTIONS_H
#define TAGACTIONS_H

#include <QList>
#include <QString>
#include <QStringList>
#include <QJsonObject>
#include <QJsonArray>

#include "tagtablemodel.h"

// Mp3tag-like actions which change the tags of the tag table, like replacing text or changing the case, grouped in named action groups.
namespace TagActions {

enum class Type {
  Replace,
  ReplaceRegex,
  Case,
  Format,
  Clear,
  Whitespace
};

enum class CaseMode {
  Lower,
  Upper,
  FirstLetter,  // First letter of the value upper case, the rest unchanged.
  Sentence,     // First letter upper case, the rest lower case.
  Title         // First letter of each word upper case, the rest lower case.
};

struct Action {
  Type type = Type::Replace;
  // The field the action changes, empty for all text fields (not for Format and Clear).
  QString field;
  QString search;
  QString replace;
  bool case_sensitive = false;
  CaseMode case_mode = CaseMode::Title;
  // The format string for Format, like "%artist% - %title%".
  QString format;

  QJsonObject ToJson() const;
  static Action FromJson(const QJsonObject &object);
  // A short description of the action for the lists, like "Replace "feat." with "ft." in Artist".
  QString Description() const;
};

struct Group {
  QString name;
  QList<Action> actions;

  QJsonObject ToJson() const;
  static Group FromJson(const QJsonObject &object);
};

// The fields which the actions change when the field is empty (all fields): the text fields, not the numbers and not the file name.
QStringList TextFields();

QString TypeName(const Type type);
QString CaseModeName(const CaseMode mode);

// Changes the case of a value, words are separated by spaces and punctuation like "-", "(", "/" and ".".
QString ChangeCase(const QString &value, const CaseMode mode);
// Trims the value and replaces repeated whitespace by one space.
QString CleanWhitespace(const QString &value);

// Applies the actions in order to the rows, each action sees the changes of the actions before it.
// Returns the changes, values which don't change are left out, a regular expression which is not valid changes nothing.
QList<TagTableModel::Change> Apply(const QList<Action> &actions, const TagTableModel *model, const QList<int> &rows);

QList<Group> LoadGroups();
void SaveGroups(const QList<Group> &groups);
// Some useful groups for the first start.
QList<Group> DefaultGroups();

}  // namespace TagActions

#endif  // TAGACTIONS_H
