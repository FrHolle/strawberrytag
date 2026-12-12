# Strawberrytag

Strawberrytag ist ein **inoffizieller Fork** des Musikplayers
[Strawberry](https://github.com/strawberrymusicplayer/strawberry).
Er ergänzt Mp3tag-artige Tag-Werkzeuge direkt in der Musikverwaltung, auch unter Linux:
Massenbearbeitung in einer Tabelle, Konverter, Aktionen, Online-Tag-Quellen, Export und einen Portable-Modus.

Die Änderungen werden vor dem Speichern angezeigt und sind bis zum Speichern rückgängig zu machen.

> **Hinweis:** Strawberrytag schreibt direkt in die Musikdateien. Vor dem Speichern eine Sicherung anlegen.

## Screenshots

![Hauptfenster mit Kontextansicht: Cover und Songtext neben der Wiedergabeliste](docs/screenshots/hauptfenster-kontext.png)

![Tag-Tabelle: mehrere Dateien gleichzeitig bearbeiten, links das Feld-Panel mit <beibehalten>, rechts eine Zeile pro Datei](docs/screenshots/tag-tabelle.png)

| Miniplayer mit Spektrogramm | Miniplayer mit Balken-Analyzer |
|---|---|
| ![Miniplayer mit Spektrogramm](docs/screenshots/miniplayer-spektrogramm.png) | ![Miniplayer mit Balken-Analyzer](docs/screenshots/miniplayer-balken.png) |

## Funktionen

| Bereich | Kurzbeschreibung | Kürzel |
|---|---|---|
| **Tag-Tabelle** | Eine Zeile pro Datei, Zellen direkt editierbar, Feld-Panel für alle markierten Dateien (`<keep>`, `<blank>`), Speichern schreibt nur geänderte Felder, Undo/Redo | Rechtsklick → *Edit in tag table...*, Strg+S |
| **Konverter** | Filename → Tag, Tag → Filename, Tag → Tag, mit Vorschau | Alt+1 / Alt+2 / Alt+3 |
| **Erweiterte Tags** | Alle Textfelder (ID3v2, Vorbis Comments, MP4, APE, ASF), z. B. `ISRC`, `BPM`, `MUSICBRAINZ_*`, `REPLAYGAIN_*` | Alt+T |
| **Aktionen** | Ersetzen, reguläre Ausdrücke, Groß-/Kleinschreibung, Formatstrings, Feld leeren, Leerzeichen bereinigen; Aktionsgruppen | Alt+6, Schnellaktion Alt+5 |
| **Online-Tag-Quellen** | MusicBrainz (ohne Anmeldung) und Discogs (eigener Token); Zuordnung Datei ↔ Titel, Cover einbetten oder als `cover.jpg` speichern | Alt+S |
| **Export** | Markierte oder alle Dateien als CSV (UTF-8 mit BOM) oder HTML-Tabelle | Schaltfläche *Export* |
| **Lyrics und Cover** | Lyrics-Editor (auch synchronisiert, LRC/SYLT), Cover-Verwaltung, Cover-Formate **AVIF** und **JPEG XL** | |
| **Musik umwandeln** | Übernimmt eingebettete Lyrics, auch synchronisierte, in die umgewandelte Datei | |
| **Miniplayer** | Rahmenloses Fenster mit eigenem Analyzer, Cover oder Songtext, optional **rundes, rotierendes Cover** | Strg+Umschalt+M |
| **Analyzer** | Farben aus der Moodbar für alle Analyzer | Rechtsklick auf den Analyzer |
| **Portable-Modus** | Einstellungen, Datenbank und Cache im Ordner `portable` neben dem Programm | |
| **Import** | Einstellungen, Bibliothek und Cover aus Strawberry oder Clementine in eine portable Kopie | Extras → *Aus Strawberry / Clementine importieren …* |

Die ausführliche Bedienung steht in [STRAWBERRYTAG.md](STRAWBERRYTAG.md),
der Funktionsumfang mit Grenzen und Historie im [FEATURE-PAPIER.md](FEATURE-PAPIER.md).

## Download

Releases: <https://github.com/FrHolle/strawberrytag/releases>

- **Linux:** AppImage für x86_64. Die GStreamer-Plugins kommen vom System.
- **Windows:** Installer (Deutsch/Englisch, eigener Installationsordner, ein installiertes Strawberry bleibt unberührt)
  oder portables ZIP. Nicht signiert, daher warnt SmartScreen beim ersten Start.
  Nicht jedes Linux-Release erscheint auch für Windows, die Releases-Seite zeigt, was jeweils verfügbar ist.

## Portable-Modus

Ordner `portable` neben die AppImage-Datei bzw. neben `strawberry.exe` legen. Dann liegen
`portable/config` (Einstellungen), `portable/data` (Datenbank) und `portable/cache` dort statt im Benutzerprofil.
Eine portable Kopie hat eine eigene Bibliothek und läuft unabhängig von anderen Installationen.
Der Discogs-Token liegt weiterhin im Schlüsselbund des Systems. Den Ordner `portable` nicht weitergeben.

## Datenschutz und Sicherheit

- Keine Telemetrie, keine Nutzungsstatistik, keine Absturzberichte.
- MusicBrainz und Discogs werden nur auf ausdrückliche Suche abgefragt.
- Keine API-Schlüssel einkompiliert. Last.fm, ListenBrainz, AcoustID, Tidal, Spotify und Genius sind im Release daher nicht nutzbar.
- Den Discogs-Token trägt jeder selbst ein (<https://www.discogs.com> → Settings → Developers).
  Er wird im Schlüsselbund gespeichert und nur per HTTPS an `api.discogs.com` gesendet.

## Bauen

Voraussetzungen wie bei Strawberry: C++20-Compiler, CMake, Qt 6, GStreamer, TagLib, KDSingleApplication und weitere
(Liste in der Dokumentation von [Strawberry](https://github.com/strawberrymusicplayer/strawberry#gear-requirements)).
Optional: `libavif` und `libjxl` für AVIF- und JPEG-XL-Cover (`-DENABLE_AVIF=ON/OFF`, `-DENABLE_JXL=ON/OFF`).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DENABLE_LAYERSHELLQT=OFF
cmake --build build -j$(nproc)
./build/strawberry
```

Tests:

```bash
cmake --build build --target tagformatparser_test tagtableeditor_test tagsourcesearch_test tagactions_test tagreader_test
```

Release zum Testen (eigenes Profil, ohne Installation): `dist/scripts/strawberrytag_build_release.sh`.

## Bekannte Grenzen

- Keine Skriptsprache wie bei Mp3tag, nur die festen Aktionstypen.
- *Tag → Filename* benennt nur im selben Ordner um.
- Die portable Kopie übernimmt die Bibliothek einer Installation nicht automatisch (Import siehe oben).
- Windows-Build nicht signiert.

## Lizenz und Hinweise

GNU General Public License Version 3 (siehe [COPYING](COPYING)), wie Strawberry, ohne jede Gewährleistung.
Strawberrytag steht in keiner Verbindung zu Strawberry oder zu Mp3tag; „Mp3tag“ ist eine Marke ihres Inhabers
und wird nur zur Beschreibung von Funktionen genannt. Metadaten von MusicBrainz stehen überwiegend unter CC0,
Discogs-Daten unterliegen den Discogs-API-Nutzungsbedingungen. Cover gehören den Rechteinhabern und sind nur
für die eigene Sammlung gedacht.
