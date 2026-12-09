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

#include "tagexport.h"

#include <QStringList>
#include <QDateTime>
#include <QLocale>

#include "tagtablemodel.h"

using namespace Qt::Literals::StringLiterals;

namespace TagExport {

namespace {

QString CellValue(const TagTableModel *model, const int row, const int column) {
  return model->data(model->index(row, column), Qt::DisplayRole).toString();
}

QString HeaderValue(const TagTableModel *model, const int column) {
  return model->headerData(column, Qt::Horizontal, Qt::DisplayRole).toString();
}

}  // namespace

QString CsvValue(const QString &value, const QChar separator) {

  // A spreadsheet runs a value starting with =, +, -, @, a tab or a carriage return as a formula, like =HYPERLINK(...) in a tag of a downloaded file.
  // An apostrophe in front makes the spreadsheet show it as text.
  if (!value.isEmpty() && (value.front() == u'=' || value.front() == u'+' || value.front() == u'-' || value.front() == u'@' || value.front() == u'\t' || value.front() == u'\r')) {
    QString quoted = u'\'' + value;
    quoted.replace(u'"', u"\"\""_s);
    return u'"' + quoted + u'"';
  }

  if (value.contains(separator) || value.contains(u'"') || value.contains(u'\n') || value.contains(u'\r')) {
    QString quoted = value;
    quoted.replace(u'"', u"\"\""_s);
    return u'"' + quoted + u'"';
  }
  return value;

}

QString ToCsv(const TagTableModel *model, const QList<int> &rows, const QList<int> &columns, const QChar separator) {

  QString csv;
  QStringList header;
  for (const int column : columns) header << CsvValue(HeaderValue(model, column), separator);
  csv += header.join(separator) + u"\r\n"_s;

  for (const int row : rows) {
    QStringList values;
    for (const int column : columns) values << CsvValue(CellValue(model, row, column), separator);
    csv += values.join(separator) + u"\r\n"_s;
  }

  return csv;

}

QString ToHtml(const TagTableModel *model, const QList<int> &rows, const QList<int> &columns, const QString &title) {

  QString html;
  html += u"<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n"_s;
  html += u"<title>"_s + title.toHtmlEscaped() + u"</title>\n"_s;
  html += u"<style>\n"
          "body { font-family: sans-serif; margin: 2em; color: #222; }\n"
          "h1 { font-size: 1.4em; }\n"
          "p.info { color: #666; }\n"
          "table { border-collapse: collapse; font-size: 0.9em; }\n"
          "th, td { border: 1px solid #ccc; padding: 4px 8px; text-align: left; vertical-align: top; }\n"
          "th { background: #f0f0f0; position: sticky; top: 0; }\n"
          "tr:nth-child(even) td { background: #fafafa; }\n"
          "</style>\n</head>\n<body>\n"_s;
  html += u"<h1>"_s + title.toHtmlEscaped() + u"</h1>\n"_s;
  html += u"<p class=\"info\">"_s + QString::number(rows.count()) + u" &middot; "_s + QLocale().toString(QDateTime::currentDateTime(), QLocale::ShortFormat).toHtmlEscaped() + u"</p>\n"_s;
  html += u"<table>\n<thead>\n<tr>"_s;
  for (const int column : columns) html += u"<th>"_s + HeaderValue(model, column).toHtmlEscaped() + u"</th>"_s;
  html += u"</tr>\n</thead>\n<tbody>\n"_s;
  for (const int row : rows) {
    html += u"<tr>"_s;
    for (const int column : columns) html += u"<td>"_s + CellValue(model, row, column).toHtmlEscaped() + u"</td>"_s;
    html += u"</tr>\n"_s;
  }
  html += u"</tbody>\n</table>\n</body>\n</html>\n"_s;

  return html;

}

}  // namespace TagExport
