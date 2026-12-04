# Strawberrytag

Ein Fork von [Strawberry](https://github.com/strawberrymusicplayer/strawberry)
mit Mp3tag-artigen Tag-Werkzeugen direkt in der Musikverwaltung.

## Tag-Tabelle

Rechtsklick in der Bibliothek oder Playlist → **Edit in tag table...**

- Eine Zeile pro Datei, Zellen direkt editierbar (Doppelklick oder F2),
  Spalten sortierbar, ein- und ausblendbar, verschiebbar.
- Feld-Panel links für alle markierten Dateien: unterschiedliche Werte stehen
  als `<keep>`, `<blank>` leert ein Feld. Mit Enter oder **Apply to selected
  files** werden die Werte übernommen.
- Geänderte Felder sind fett und rot, geänderte Zeilen haben ein `*`.
- **Save** (Strg+S) schreibt nur die geänderten Felder, alle anderen Tags
  bleiben unverändert. Rückgängig/Wiederherstellen (Strg+Z / Strg+Umschalt+Z)
  bis zum Speichern.
- Cover-Vorschau des eingebetteten Covers.

## Konverter (mit Vorschau)

- **Filename - Tag** (Alt+1): z. B. `%track% - %artist% - %title%`,
  `%dummy%` überspringt Teile, `/` greift auf Ordner zu
  (`%artist%/%album%/%track% %title%`).
- **Tag - Filename** (Alt+2): z. B. `%track2% - %artist% - %title%`;
  `%track2%`/`%disc2%` sind zweistellig. Umbenannt wird beim Speichern.
- **Tag - Tag** (Alt+3): Zielfeld + Formatstring, z. B. `%title% (%year%)`.
- Zuletzt verwendete Formatstrings werden gemerkt.

## Erweiterte Tags (Alt+T)

Alle Textfelder der Dateien (ID3v2, Vorbis Comments, MP4, APE, ASF) über
TagLibs PropertyMap: z. B. `ISRC`, `BPM`, `LABEL`, `MUSICBRAINZ_*`,
`REPLAYGAIN_*` oder beliebige eigene Felder. Felder hinzufügen, bearbeiten,
löschen – auch für mehrere Dateien gleichzeitig (`<keep>`). Mehrere Werte
werden mit `\\` getrennt. Eingebettete Cover und synchronisierte Lyrics
bleiben erhalten.

## Online-Tag-Quellen (Alt+S)

Textsuche nach Interpret + Album bei **MusicBrainz** (ohne Anmeldung) oder
**Discogs** (persönlicher Token von discogs.com → Settings → Developers).

- Release-Liste mit Jahr, Land, Format, Titelanzahl und Label.
- Zuordnung der markierten Dateien zu den Titeln: nach Titelnummer, nach
  Dateiname, nach Länge, mit Nach oben/unten oder per Drag & Drop.
- Auswahl der zu übernehmenden Felder (Titel, Interpret, Album,
  Album-Interpret, Titel-Nr., CD-Nr. bei mehreren CDs, Jahr, Genre).
- Cover der Release: in alle Dateien einbetten und/oder als `cover.jpg` im
  Albumordner speichern. Das Cover wird sofort geschrieben, die Tags landen
  in der Tabelle und werden mit **Speichern** geschrieben.
- MusicBrainz wird auf eine Anfrage pro Sekunde gedrosselt.

## Lyrics und Cover

- **Lyrics...** öffnet den Lyrics-Editor für die markierten Dateien:
  normale Lyrics und synchronisierte Lyrics (LRC/SYLT), Suche bei
  Lyrics-Anbietern.
- **Cover and details...** öffnet den Tag-Editor mit Cover-Verwaltung:
  Cover aus Datei/URL laden, online suchen, einbetten, speichern, löschen.

## Bauen

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DENABLE_LAYERSHELLQT=OFF
cmake --build build -j$(nproc)
./build/strawberry
```

Unter Linux Mint 22 wird KDSingleApplication ≥ 1.1.0 benötigt
(`-DCMAKE_PREFIX_PATH=$HOME/.local` nach eigenem Build).

Tests: `cmake --build build --target tagformatparser_test tagtableeditor_test tagsourcesearch_test tagreader_test`
