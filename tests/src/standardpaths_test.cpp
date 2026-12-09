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

#include "gtest_include.h"

#include <QString>
#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QCoreApplication>
#include <QSettings>

#include "core/standardpaths.h"
#include "core/settings.h"

using namespace Qt::Literals::StringLiterals;

namespace {

class StandardPathsPortableTest : public ::testing::Test {
 protected:
  void TearDown() override {
    StandardPaths::SetPortableDirectory(QString());
  }
};

TEST_F(StandardPathsPortableTest, NotPortableByDefault) {

  StandardPaths::SetPortableDirectory(QString());
  EXPECT_FALSE(StandardPaths::IsPortable());
  EXPECT_TRUE(StandardPaths::PortableDirectory().isEmpty());

}

TEST_F(StandardPathsPortableTest, LocationsAreInPortableDirectory) {

  QTemporaryDir temp_dir;
  ASSERT_TRUE(temp_dir.isValid());
  const QString portable = QDir::cleanPath(temp_dir.path() + u"/Strawberry/portable"_s);

  StandardPaths::SetPortableDirectory(portable);
  ASSERT_TRUE(StandardPaths::IsPortable());
  EXPECT_EQ(StandardPaths::PortableDirectory(), portable);

  EXPECT_EQ(StandardPaths::WritableLocation(StandardPaths::StandardLocation::AppConfigLocation), portable + u"/config"_s);
  EXPECT_EQ(StandardPaths::WritableLocation(StandardPaths::StandardLocation::AppDataLocation), portable + u"/data"_s);
  EXPECT_EQ(StandardPaths::WritableLocation(StandardPaths::StandardLocation::AppLocalDataLocation), portable + u"/data"_s);
  EXPECT_EQ(StandardPaths::WritableLocation(StandardPaths::StandardLocation::CacheLocation), portable + u"/cache"_s);
  EXPECT_EQ(StandardPaths::WritableLocation(StandardPaths::StandardLocation::GenericCacheLocation), portable + u"/cache"_s);

  // Locations of the user's own files stay where they are.
  EXPECT_FALSE(StandardPaths::WritableLocation(StandardPaths::StandardLocation::MusicLocation).startsWith(portable));
  EXPECT_FALSE(StandardPaths::WritableLocation(StandardPaths::StandardLocation::TempLocation).startsWith(portable));

}

TEST_F(StandardPathsPortableTest, SettingsAreStoredInPortableDirectory) {

  QTemporaryDir temp_dir;
  ASSERT_TRUE(temp_dir.isValid());
  const QString portable = QDir::cleanPath(temp_dir.path() + u"/portable"_s);
  ASSERT_TRUE(QDir().mkpath(portable));

  // Like in main(), the settings file is named after the organization and the application.
  const QString organization_name = QCoreApplication::organizationName();
  QCoreApplication::setOrganizationName(u"Strawberry"_s);

  StandardPaths::SetPortableDirectory(portable);
  QString filename;
  {
    Settings s;
    s.setValue(u"PortableTest/value"_s, 42);
    s.sync();
    EXPECT_EQ(s.status(), QSettings::NoError);
    filename = s.fileName();
  }
  EXPECT_TRUE(QDir::cleanPath(filename).startsWith(portable + u"/config/"_s)) << filename.toStdString();
  EXPECT_TRUE(QFileInfo::exists(filename));

  {
    Settings s;
    EXPECT_EQ(s.value(u"PortableTest/value"_s).toInt(), 42);
  }

  QCoreApplication::setOrganizationName(organization_name);

}

}  // namespace
