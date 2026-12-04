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

#include <QByteArray>
#include <QString>

#include "tagtable/tagsourcesearch.h"
#include "tagtable/tagsourcedialog.h"
#include "tagtable/tagtablemodel.h"

using namespace Qt::Literals::StringLiterals;

// clazy:excludeall=returning-void-expression

namespace {

// Shortened replies in the format of the MusicBrainz web service.
const QByteArray kMusicBrainzSearch = R"json({"created":"2026-12-04T06:58:25.965Z","count":30,"offset":0,"releases":[
  {"id":"c6102664-c9e6-438e-aff7-936a1f82d16e","score":100,"title":"Moon Safari","status":"Official",
   "artist-credit":[{"name":"Air","artist":{"id":"cb67438a-7f50-4f2b-a6f1-2bb2729fd538","name":"Air"}}],
   "date":"1998-01-19","country":"GB","track-count":10,
   "label-info":[{"label":{"id":"43367ec8-5213-4d87-b8b6-758412a81cc2","name":"Source"}}],
   "media":[{"format":"CD","disc-count":16,"track-count":10}]},
  {"id":"00000000-0000-4000-8000-000000000002","title":"Moon Safari","artist-credit":[{"name":"Air","joinphrase":" & "},{"name":"Guest"}],
   "date":"","track-count":20,"media":[{"format":"CD"},{"format":"CD"}]}
]})json";

const QByteArray kMusicBrainzRelease = R"json({"id":"c6102664-c9e6-438e-aff7-936a1f82d16e","title":"Moon Safari","date":"1998-01-19",
  "artist-credit":[{"name":"Air","joinphrase":""}],
  "cover-art-archive":{"artwork":true,"front":true,"back":true,"count":17,"darkened":false},
  "genres":[],
  "release-group":{"genres":[{"name":"ambient","count":1},{"name":"downtempo","count":19}]},
  "media":[{"position":1,"format":"CD","tracks":[
    {"position":1,"number":"1","title":"La Femme d’argent","length":431293,"artist-credit":[{"name":"Air"}]},
    {"position":2,"number":"2","title":"Sexy Boy","length":298000,"artist-credit":[{"name":"Air"}]}
  ]}]})json";

const QByteArray kDiscogsSearch = R"json({"pagination":{"page":1,"pages":1,"per_page":25,"items":1},"results":[
  {"id":2004,"type":"release","title":"Air (2) - Moon Safari","year":"1998","country":"France",
   "format":["CD","Album"],"label":["Source","Virgin"],"genre":["Electronic"],"style":["Downtempo"],
   "cover_image":"https://i.discogs.com/cover.jpg"}
]})json";

const QByteArray kDiscogsRelease = R"json({"id":2004,"title":"Moon Safari","year":1998,
  "artists":[{"name":"Air (2)","anv":"","join":""}],
  "genres":["Electronic"],"labels":[{"name":"Source","catno":"7243 8 44978 2 0"}],
  "images":[{"type":"secondary","uri":"https://i.discogs.com/back.jpg"},{"type":"primary","uri":"https://i.discogs.com/front.jpg"}],
  "tracklist":[
    {"position":"","type_":"heading","title":"CD 1","duration":""},
    {"position":"1-1","type_":"track","title":"La Femme D'Argent","duration":"7:11"},
    {"position":"1-2","type_":"track","title":"Sexy Boy","duration":"4:58","artists":[{"name":"Air (2)","anv":"","join":"Feat."},{"name":"Guest","anv":"","join":""}]},
    {"position":"2-1","type_":"track","title":"Bonus","duration":"1:02:03"}
  ]})json";

}  // namespace

TEST(TagSourceSearchTest, ParseMusicBrainzSearch) {

  QString error;
  const TagSourceSearch::ReleaseList releases = TagSourceSearch::ParseMusicBrainzSearch(kMusicBrainzSearch, &error);
  ASSERT_EQ(releases.count(), 2);
  const TagSourceSearch::Release &release = releases.first();
  EXPECT_EQ(release.id, u"c6102664-c9e6-438e-aff7-936a1f82d16e"_s);
  EXPECT_EQ(release.title, u"Moon Safari"_s);
  EXPECT_EQ(release.artist, u"Air"_s);
  EXPECT_EQ(release.year, 1998);
  EXPECT_EQ(release.country, u"GB"_s);
  EXPECT_EQ(release.format, u"CD"_s);
  EXPECT_EQ(release.label, u"Source"_s);
  EXPECT_EQ(release.track_count, 10);
  EXPECT_EQ(release.cover_url.toString(), u"https://coverartarchive.org/release/c6102664-c9e6-438e-aff7-936a1f82d16e/front-500"_s);
  EXPECT_EQ(releases.at(1).artist, u"Air & Guest"_s);
  EXPECT_EQ(releases.at(1).year, -1);
  EXPECT_EQ(releases.at(1).disc_count, 2);

}

TEST(TagSourceSearchTest, ParseMusicBrainzRelease) {

  TagSourceSearch::Release release;
  release.source = TagSourceSearch::Source::MusicBrainz;
  release.cover_url = QUrl(u"https://coverartarchive.org/release/x/front-500"_s);
  QString error;
  ASSERT_TRUE(TagSourceSearch::ParseMusicBrainzRelease(kMusicBrainzRelease, &release, &error));
  EXPECT_EQ(release.title, u"Moon Safari"_s);
  EXPECT_EQ(release.year, 1998);
  EXPECT_EQ(release.genre, u"Downtempo"_s);
  EXPECT_EQ(release.disc_count, 1);
  ASSERT_EQ(release.tracks.count(), 2);
  EXPECT_EQ(release.tracks.at(0).title, u"La Femme d’argent"_s);
  EXPECT_EQ(release.tracks.at(0).track, 1);
  EXPECT_EQ(release.tracks.at(0).disc, 1);
  EXPECT_EQ(release.tracks.at(0).length_msec, 431293);
  EXPECT_EQ(release.tracks.at(1).artist, u"Air"_s);
  EXPECT_TRUE(release.cover_url.isValid());

}

TEST(TagSourceSearchTest, ParseInvalidJson) {

  QString error;
  EXPECT_TRUE(TagSourceSearch::ParseMusicBrainzSearch("not json", &error).isEmpty());
  EXPECT_FALSE(error.isEmpty());
  TagSourceSearch::Release release;
  EXPECT_FALSE(TagSourceSearch::ParseDiscogsRelease("{}", &release, &error));

}

TEST(TagSourceSearchTest, ParseDiscogsSearch) {

  const TagSourceSearch::ReleaseList releases = TagSourceSearch::ParseDiscogsSearch(kDiscogsSearch);
  ASSERT_EQ(releases.count(), 1);
  const TagSourceSearch::Release &release = releases.first();
  EXPECT_EQ(release.source, TagSourceSearch::Source::Discogs);
  EXPECT_EQ(release.id, u"2004"_s);
  EXPECT_EQ(release.artist, u"Air"_s);
  EXPECT_EQ(release.title, u"Moon Safari"_s);
  EXPECT_EQ(release.year, 1998);
  EXPECT_EQ(release.format, u"CD, Album"_s);
  EXPECT_EQ(release.label, u"Source"_s);
  EXPECT_EQ(release.genre, u"Electronic"_s);

}

TEST(TagSourceSearchTest, ParseDiscogsRelease) {

  TagSourceSearch::Release release;
  release.source = TagSourceSearch::Source::Discogs;
  ASSERT_TRUE(TagSourceSearch::ParseDiscogsRelease(kDiscogsRelease, &release));
  EXPECT_EQ(release.artist, u"Air"_s);
  EXPECT_EQ(release.cover_url.toString(), u"https://i.discogs.com/front.jpg"_s);
  EXPECT_EQ(release.disc_count, 2);
  ASSERT_EQ(release.tracks.count(), 3);
  EXPECT_EQ(release.tracks.at(0).disc, 1);
  EXPECT_EQ(release.tracks.at(0).track, 1);
  EXPECT_EQ(release.tracks.at(0).length_msec, 431000);
  EXPECT_EQ(release.tracks.at(1).artist, u"Air Feat. Guest"_s);
  EXPECT_EQ(release.tracks.at(2).disc, 2);
  EXPECT_EQ(release.tracks.at(2).track, 1);
  EXPECT_EQ(release.tracks.at(2).length_msec, 3723000);

}

TEST(TagSourceSearchTest, CleanDiscogsArtistAndDuration) {

  EXPECT_EQ(TagSourceSearch::CleanDiscogsArtist(u"Air (2)"_s), u"Air"_s);
  EXPECT_EQ(TagSourceSearch::CleanDiscogsArtist(u"Mike + The Mechanics"_s), u"Mike + The Mechanics"_s);
  EXPECT_EQ(TagSourceSearch::ParseDuration(u"3:45"_s), 225000);
  EXPECT_EQ(TagSourceSearch::ParseDuration(u""_s), 0);
  EXPECT_EQ(TagSourceSearch::ParseDuration(u"x:10"_s), 0);

}

TEST(TagSourceSearchTest, ChangesForRelease) {

  TagTableModel model;
  SongList songs;
  for (int i = 0; i < 3; ++i) {
    Song song;
    song.set_url(QUrl::fromLocalFile(u"/music/%1.mp3"_s.arg(i)));
    song.set_track(3 - i);
    song.set_length_nanosec((i == 0 ? 298 : i == 1 ? 431 : 100) * 1000000000LL);
    song.set_valid(true);
    songs << song;
  }
  model.SetSongs(songs);

  // The files have unique track numbers, they are sorted by them.
  const QList<int> rows = {0, 1, 2};
  EXPECT_EQ(TagSourceDialog::DefaultOrder(&model, rows), QList<int>({2, 1, 0}));

  TagSourceSearch::Release release;
  ASSERT_TRUE(TagSourceSearch::ParseMusicBrainzRelease(kMusicBrainzRelease, &release));

  // By length, file 1 (431 s) is the first track, file 0 (298 s) the second, file 2 has no track.
  const QList<int> by_length = TagSourceDialog::OrderByDuration(&model, rows, release);
  EXPECT_EQ(by_length, QList<int>({1, 0, 2}));

  const QList<TagTableModel::Change> changes = TagSourceDialog::ChangesForRelease(release, by_length, QStringList() << u"title"_s << u"track"_s << u"disc"_s << u"year"_s);
  // Title, track and year for two files, no disc for a release with one disc.
  ASSERT_EQ(changes.count(), 6);
  EXPECT_EQ(changes.at(0).row, 1);
  EXPECT_EQ(changes.at(0).field, u"title"_s);
  EXPECT_EQ(changes.at(0).value, u"La Femme d’argent"_s);
  EXPECT_EQ(changes.at(1).value, u"1"_s);
  EXPECT_EQ(changes.at(2).value, u"1998"_s);
  EXPECT_EQ(changes.at(3).row, 0);
  EXPECT_EQ(changes.at(3).value, u"Sexy Boy"_s);

}
