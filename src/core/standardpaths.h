/*
 * Strawberry Music Player
 * Copyright 2025, Jonas Kvinge <jonas@jkvinge.net>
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

#ifndef STANDARDPATHS_H
#define STANDARDPATHS_H

#include <QStandardPaths>
#include <QString>

class StandardPaths {
  Q_GADGET

 public:
  using StandardLocation = QStandardPaths::StandardLocation;
  static QString WritableLocation(const StandardLocation type);

  // Name of the directory next to the executable (or next to the AppImage) which turns on the portable mode.
  static const char *kPortableDirectoryName;

  // Turns on the portable mode when a writable directory named kPortableDirectoryName exists next to the executable, or next to the AppImage.
  // Settings, collection database and cache are then stored in that directory instead of the user profile.
  // Must be called after QCoreApplication is created and before anything reads settings or paths.
  // Returns the portable directory, or an empty string when the portable mode is off.
  static QString InitPortableMode();

  // Turns on the portable mode with the given directory, an empty directory turns it off.
  static void SetPortableDirectory(const QString &directory);

  static bool IsPortable();
  static QString PortableDirectory();

 private:
  static void AppendOrganizationAndApplication(QString &path);
  static QString portable_directory_;
};

#endif  // STANDARDPATHS_H
