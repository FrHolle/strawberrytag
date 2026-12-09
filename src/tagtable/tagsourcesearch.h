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

#ifndef TAGSOURCESEARCH_H
#define TAGSOURCESEARCH_H

#include <QObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QByteArray>
#include <QUrl>
#include <QPointer>
#include <QElapsedTimer>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

// Searches releases (albums) by artist and album at MusicBrainz or Discogs, and loads their track lists, like the tag sources of Mp3tag.
class TagSourceSearch : public QObject {
  Q_OBJECT

 public:
  enum class Source {
    MusicBrainz,
    Discogs
  };

  struct Track {
    int disc = -1;
    int track = -1;
    QString title;
    QString artist;
    qint64 length_msec = 0;
  };

  struct Release {
    Source source = Source::MusicBrainz;
    QString id;
    QString title;
    QString artist;
    int year = -1;
    QString country;
    QString format;
    QString label;
    QString genre;
    int track_count = 0;
    // The number of discs, the disc number is only set in the tags for releases with more than one disc.
    int disc_count = 1;
    QUrl cover_url;
    QList<Track> tracks;
    // For a search by title: the position and title of the found track, like "2-5 Title".
    QString found_track;
  };
  using ReleaseList = QList<Release>;

  explicit TagSourceSearch(QNetworkAccessManager *network, QObject *parent = nullptr);
  ~TagSourceSearch() override;

  static QString SourceName(const Source source);

  // The personal access token for Discogs, which needs authentication for searching.
  void set_discogs_token(const QString &token) { discogs_token_ = token; }

  // Searches releases by artist and album, with a title only the releases containing a track with that title.
  void SearchReleases(const Source source, const QString &artist, const QString &album, const QString &title = QString());
  void LoadRelease(const Release &release);
  void LoadCover(const QUrl &url);
  void CancelAll();

  // The parsers of the replies, public for the tests.
  static ReleaseList ParseMusicBrainzSearch(const QByteArray &data, QString *error = nullptr);
  // The releases of the recordings found by a recording search, each release once.
  static ReleaseList ParseMusicBrainzRecordingSearch(const QByteArray &data, QString *error = nullptr);
  static bool ParseMusicBrainzRelease(const QByteArray &data, Release *release, QString *error = nullptr);
  static ReleaseList ParseDiscogsSearch(const QByteArray &data, QString *error = nullptr);
  static bool ParseDiscogsRelease(const QByteArray &data, Release *release, QString *error = nullptr);
  // Discogs adds a number in brackets to artists with the same name, like "Air (2)".
  static QString CleanDiscogsArtist(const QString &artist);
  // Parses a duration like "3:45" or "1:02:03".
  static qint64 ParseDuration(const QString &duration);
  // The index of the track of the release with the given title, ignoring case, spaces and punctuation, or -1.
  // An equal title is preferred, otherwise a title containing the other one.
  static int FindTrackByTitle(const Release &release, const QString &title);
  // Lower case letters and digits only, so "The Wrong Door!" and "the wrong door" are equal.
  static QString NormalizedTitle(const QString &title);

 Q_SIGNALS:
  void ReleasesFound(const TagSourceSearch::ReleaseList &releases, const QString &error);
  void ReleaseLoaded(const TagSourceSearch::Release &release, const QString &error);
  void CoverLoaded(const QUrl &url, const QByteArray &data, const QString &mimetype, const QString &error);

 private:
  QNetworkReply *Get(const QUrl &url, const Source source);
  // Sends the request, MusicBrainz requests are delayed to send at most one per second, as MusicBrainz requires.
  // The handler is not called when the requests are cancelled before the reply.
  void Request(const QUrl &url, const Source source, const bool throttle, const std::function<void(QNetworkReply *reply, const QByteArray &data)> &handler);
  static QString ReplyError(QNetworkReply *reply, const QByteArray &data);

  QNetworkAccessManager *network_;
  QString discogs_token_;
  QList<QPointer<QNetworkReply>> replies_;
  QElapsedTimer musicbrainz_timer_;
  // Incremented when the requests are cancelled, so delayed requests are not sent.
  int generation_;
};

#endif  // TAGSOURCESEARCH_H
