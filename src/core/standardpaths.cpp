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

#include <QtGlobal>
#include <QString>
#include <QDir>
#include <QCoreApplication>
#include <QFileInfo>
#include <QSettings>

#include "standardpaths.h"

using namespace Qt::StringLiterals;

const char *StandardPaths::kPortableDirectoryName = "portable";
QString StandardPaths::portable_directory_;

QString StandardPaths::InitPortableMode() {

  // Inside an AppImage the executable is in a temporary mount, the directory has to be next to the AppImage file itself.
  QString base_directory;
  const QString appimage = qEnvironmentVariable("APPIMAGE");
  if (!appimage.isEmpty() && QFileInfo(appimage).isFile()) {
    base_directory = QFileInfo(appimage).absolutePath();
  }
  else {
    base_directory = QCoreApplication::applicationDirPath();
  }
  if (base_directory.isEmpty()) return QString();

  const QFileInfo portable_info(QDir(base_directory).filePath(QLatin1String(kPortableDirectoryName)));
  if (!portable_info.isDir() || !portable_info.isWritable()) return QString();

  SetPortableDirectory(portable_info.absoluteFilePath());

  return portable_directory_;

}

void StandardPaths::SetPortableDirectory(const QString &directory) {

  portable_directory_ = directory.isEmpty() ? QString() : QDir::cleanPath(QDir(directory).absolutePath());
  if (portable_directory_.isEmpty()) return;

  // Settings are stored as an INI file in the portable directory, also on Windows instead of the registry.
  // On Unix the native format is the INI format, its path is set too.
  const QString config_directory = portable_directory_ + "/config"_L1;
  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, config_directory);
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
  QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, config_directory);
#endif

}

bool StandardPaths::IsPortable() {

  return !portable_directory_.isEmpty();

}

QString StandardPaths::PortableDirectory() {

  return portable_directory_;

}

void StandardPaths::AppendOrganizationAndApplication(QString &path) {

  const QString organization_name = QCoreApplication::organizationName().toLower();
  if (!organization_name.isEmpty()) {
    path += u'/' + organization_name;
  }
  const QString application_name = QCoreApplication::applicationName().toLower();
  if (!application_name.isEmpty()) {
    path += u'/' + application_name;
  }

}

QString StandardPaths::WritableLocation(const StandardLocation type) {

  if (!portable_directory_.isEmpty()) {
    switch (type) {
      case StandardLocation::ConfigLocation:
      case StandardLocation::GenericConfigLocation:
      case StandardLocation::AppConfigLocation:
        return portable_directory_ + "/config"_L1;
      case StandardLocation::AppDataLocation:
      case StandardLocation::AppLocalDataLocation:
      case StandardLocation::GenericDataLocation:
        return portable_directory_ + "/data"_L1;
      case StandardLocation::CacheLocation:
      case StandardLocation::GenericCacheLocation:
        return portable_directory_ + "/cache"_L1;
      default:
        break;
    }
  }

#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
  switch (type) {
    case StandardLocation::CacheLocation:
    case StandardLocation::GenericCacheLocation:{
      QString cache_location = qEnvironmentVariable("XDG_CACHE_HOME");
      if (!cache_location.startsWith(u'/')) {
        cache_location.clear();
      }
      if (cache_location.isEmpty()) {
        cache_location = QDir::homePath() + "/.cache"_L1;
      }
      if (type == QStandardPaths::CacheLocation) {
        AppendOrganizationAndApplication(cache_location);
      }
      return cache_location;
    }
    case StandardLocation::AppDataLocation:
    case StandardLocation::AppLocalDataLocation:
    case StandardLocation::GenericDataLocation:{
      QString data_location = qEnvironmentVariable("XDG_DATA_HOME");
      if (!data_location.startsWith(u'/')) {
        data_location.clear();
      }
      if (data_location.isEmpty()) {
        data_location = QDir::homePath() + "/.local/share"_L1;
      }
      if (type == StandardLocation::AppDataLocation || type == StandardLocation::AppLocalDataLocation) {
        AppendOrganizationAndApplication(data_location);
      }
      return data_location;
    }
    default:
      break;
  }
#endif

  return QStandardPaths::writableLocation(type);

}
