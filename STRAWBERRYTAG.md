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

## Aktionen (Alt+6) und Schnellaktion (Alt+5)

Aktionsgruppen wie bei Mp3tag, gespeichert in den Einstellungen:

- Aktionstypen: Ersetzen, Ersetzen mit regulärem Ausdruck (`$1`/`\1` für
  Gruppen), Groß-/Kleinschreibung (klein, GROSS, erster Buchstabe, Satz,
  Jedes Wort Groß), Format-Zeichenkette (`%artist% - %title%`, `%track2%`),
  Feld leeren, Leerzeichen bereinigen.
- Jede Aktion wirkt auf ein Feld, alle Textfelder oder den Dateinamen.
- Angehakte Gruppen laufen nacheinander auf den markierten Dateien, mit
  Vorschau der Anzahl geänderter Werte. Gruppen stehen auch direkt im
  Menü **Aktionen**. Alles landet rückgängig machbar in der Tabelle.
- Vorgaben: „feat.“ vereinheitlichen, Aufräumen, Unterstriche zu Leerzeichen.

## Export (CSV/HTML)

**Export** schreibt die markierten Dateien (oder alle) in der aktuellen
Sortierung mit den sichtbaren Spalten als CSV (Semikolon, Komma oder Tab,
UTF-8 mit BOM für Excel/LibreOffice) oder als HTML-Tabelle.

## Lyrics und Cover

- **Lyrics...** öffnet den Lyrics-Editor für die markierten Dateien:
  normale Lyrics und synchronisierte Lyrics (LRC/SYLT), Suche bei
  Lyrics-Anbietern.
- **Cover and details...** öffnet den Tag-Editor mit Cover-Verwaltung:
  Cover aus Datei/URL laden, online suchen, einbetten, speichern, löschen.

## Rechtliches und Hinweise

- **Lizenz:** GNU General Public License Version 3 (siehe `COPYING`), wie
  Strawberry. Ohne jede Gewährleistung (GPLv3 §§ 15–16).
- **Kein offizielles Projekt:** Strawberrytag ist ein inoffizieller Fork und
  steht in keiner Verbindung zu Strawberry oder zu Mp3tag. „Mp3tag“ ist eine
  Marke ihres Inhabers und wird hier nur zur Beschreibung von Funktionen genannt.
- **Datensicherung:** Strawberrytag schreibt direkt in die Musikdateien. Vor
  dem Speichern eine Sicherung anlegen.
- **Zugangsdaten:** In Strawberrytag sind keine API-Schlüssel fest eingebaut
  (das Release-Skript und der AppImage-Build brechen ab, wenn doch welche
  eingebaut würden). Den Discogs-Token trägt jeder selbst im Programm ein. Er
  wird im Schlüsselbund des Systems gespeichert (KWallet, GNOME-Schlüsselbund,
  libsecret) und nur per HTTPS an `api.discogs.com` gesendet, nie an andere
  Server, auch nicht bei Weiterleitungen. Ist kein Schlüsselbund verfügbar,
  liegt er nur verschleiert in der Einstellungsdatei; das zeigt der Dialog an.
  Entfernen: das Token-Feld leeren. Einstellungen und den Ordner `profil`
  nicht weitergeben.
- **Online-Daten:** Metadaten von MusicBrainz stehen größtenteils unter CC0,
  Discogs-Daten unterliegen den Discogs-API-Nutzungsbedingungen. Cover-Bilder
  gehören ihren Rechteinhabern und sind nur für die eigene Musiksammlung
  gedacht, nicht zur Weitergabe.

## Bauen

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DENABLE_LAYERSHELLQT=OFF
cmake --build build -j$(nproc)
./build/strawberry
```

Unter Linux Mint 22 wird KDSingleApplication ≥ 1.1.0 benötigt
(`-DCMAKE_PREFIX_PATH=$HOME/.local` nach eigenem Build).

Tests: `cmake --build build --target tagformatparser_test tagtableeditor_test tagsourcesearch_test tagactions_test tagreader_test`

Release zum Testen (eigenes Profil, ohne Installation):
`dist/scripts/strawberrytag_build_release.sh` → `../release/strawberrytag-starten.sh`
