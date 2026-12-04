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

#ifndef TAGEXPORT_H
#define TAGEXPORT_H

#include <QList>
#include <QString>
#include <QChar>

class TagTableModel;

// Exports the rows of the tag table with the given columns as CSV or HTML, like the export of Mp3tag.
namespace TagExport {

// Quotes a CSV value when it contains the separator, a quote or a line break.
QString CsvValue(const QString &value, const QChar separator);
QString ToCsv(const TagTableModel *model, const QList<int> &rows, const QList<int> &columns, const QChar separator);
QString ToHtml(const TagTableModel *model, const QList<int> &rows, const QList<int> &columns, const QString &title);

}  // namespace TagExport

#endif  // TAGEXPORT_H
