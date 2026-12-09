#!/usr/bin/env python3
# Adds the German translations of the Strawberrytag strings to src/translations/strawberry_de_DE.ts,
# without reformatting the file like lupdate does, so the diff stays small.
# Usage: lupdate -locations none -no-obsolete src/tagtable src/collection/collectionview.cpp src/core/mainwindow.cpp -ts /tmp/new.ts
#        python3 dist/scripts/strawberrytag_translations_de.py /tmp/new.ts

import sys
import re
import xml.etree.ElementTree as ET
from html import escape

TS_FILE = 'src/translations/strawberry_de_DE.ts'

# The contexts of the Strawberrytag code, all their strings are added.
OWN_CONTEXTS = {'TagTableModel', 'TagTableEditor', 'TagConverterDialog', 'ExtendedTagsDialog', 'TagSourceDialog', 'TagSourceSearch', 'TagActions', 'TagActionEditDialog', 'TagActionsDialog'}
# Strings of Strawberrytag in shared contexts.
SHARED_STRINGS = {
  'QObject': {'<keep>', '<blank>'},
  'CollectionView': {'Edit in tag table...'},
  'MainWindow': {'Edit in tag table...'},
}

DE = {
  # Shared
  '<keep>': '<beibehalten>',
  '<blank>': '<leer>',
  'Edit in tag table...': 'In Tag-Tabelle bearbeiten …',
  # Fields
  'Filename': 'Dateiname',
  'Title': 'Titel',
  'Artist': 'Interpret',
  'Album': 'Album',
  'Album artist': 'Album-Interpret',
  'Track': 'Titel-Nr.',
  'Disc': 'CD-Nr.',
  'Year': 'Jahr',
  'Genre': 'Genre',
  'Composer': 'Komponist',
  'Performer': 'Besetzung',
  'Grouping': 'Sortierung',
  'Comment': 'Kommentar',
  'Lyrics': 'Songtexte',
  'Cover': 'Cover',
  'Length': 'Länge',
  'Bit rate': 'Bitrate',
  'Sample rate': 'Abtastrate',
  'File type': 'Dateityp',
  'Path': 'Pfad',
  'Extension': 'Erweiterung',
  'Text': 'Text',
  'Synced': 'Synchronisiert',
  'Embedded': 'Eingebettet',
  'Edit %1': '%1 bearbeiten',
  # Extended tags
  'Add field...': 'Feld hinzufügen...',
  'Remove field': 'Feld entfernen',
  'Extended tags': 'Erweiterte Tags',
  'Field': 'Feld',
  'Value': 'Wert',
  'Multiple values of a field are separated by %1. Embedded covers and synchronized lyrics are not shown here, they are kept.':
    'Mehrere Werte eines Feldes werden durch %1 getrennt. Eingebettete Cover und synchronisierte Songtexte werden hier nicht angezeigt, sie bleiben erhalten.',
  'Reading tags...': 'Tags werden gelesen...',
  'Cancel': 'Abbrechen',
  '%1 files selected': '%1 Dateien ausgewählt',
  'Could not read: %1': 'Konnte nicht gelesen werden: %1',
  'Add field': 'Feld hinzufügen',
  'Field name (any name can be entered):': 'Feldname (beliebiger Name möglich):',
  'Writing tags...': 'Tags werden geschrieben...',
  'Could not write the tags of these files:': 'Die Tags dieser Dateien konnten nicht geschrieben werden:',
  'These fields are not supported by the tag format of some files and were not saved: %1':
    'Diese Felder werden vom Tag-Format einiger Dateien nicht unterstützt und wurden nicht gespeichert: %1',
  # Converters
  'Converter: Filename - Tag': 'Konverter: Dateiname - Tag',
  'Converter: Tag - Filename': 'Konverter: Tag - Dateiname',
  'Converter: Tag - Tag': 'Konverter: Tag - Tag',
  'Field:': 'Feld:',
  'Format string:': 'Formatstring:',
  'Placeholders: %1': 'Platzhalter: %1',
  '%dummy% ignores a part of the file name, "/" matches directories like %artist%/%album%/%title%.':
    '%dummy% überspringt einen Teil des Dateinamens, "/" greift auf Ordner zu, z. B. %artist%/%album%/%title%.',
  '%track2% and %disc2% are zero-padded to two digits, %% is a percent sign.':
    '%track2% und %disc2% werden zweistellig mit führender Null ausgegeben, %% ist ein Prozentzeichen.',
  'Old': 'Alt',
  'New': 'Neu',
  '(no match)': '(keine Übereinstimmung)',
  'The format string needs at least one known placeholder like %title%.': 'Der Formatstring braucht mindestens einen bekannten Platzhalter wie %title%.',
  'Enter a format string.': 'Bitte einen Formatstring eingeben.',
  '%1 of %2 files will be changed.': '%1 von %2 Dateien werden geändert.',
  # Tag table
  'Tag table': 'Tag-Tabelle',
  'Save': 'Speichern',
  'Undo': 'Rückgängig',
  'Redo': 'Wiederherstellen',
  'Reload': 'Neu laden',
  'Filename - Tag...': 'Dateiname - Tag...',
  'Tag - Filename...': 'Tag - Dateiname...',
  'Tag - Tag...': 'Tag - Tag...',
  'Converters': 'Konverter',
  'Extended tags...': 'Erweiterte Tags...',
  'Lyrics...': 'Songtexte …',
  'Cover and details...': 'Cover und Details...',
  'Columns': 'Spalten',
  'Close': 'Schließen',
  'Apply to selected files': 'Auf ausgewählte Dateien anwenden',
  'Applies the fields which were changed above to all selected files, press Save to write them.':
    'Überträgt die oben geänderten Felder auf alle ausgewählten Dateien, mit Speichern werden sie geschrieben.',
  'The tag table has unsaved changes. Save them before opening other files?':
    'Die Tag-Tabelle hat ungespeicherte Änderungen. Vor dem Öffnen anderer Dateien speichern?',
  "The same file name can't be set for several files, use the converter Tag - Filename instead.":
    'Derselbe Dateiname kann nicht für mehrere Dateien gesetzt werden, bitte den Konverter Tag - Dateiname verwenden.',
  'No embedded cover': 'Kein eingebettetes Cover',
  '%1 of %2 selected files have an embedded cover': '%1 von %2 ausgewählten Dateien haben ein eingebettetes Cover',
  'The tag table has unsaved changes. They need to be saved before editing the extended tags. Save them now?':
    'Die Tag-Tabelle hat ungespeicherte Änderungen. Sie müssen vor dem Bearbeiten der erweiterten Tags gespeichert werden. Jetzt speichern?',
  'The tag table has unsaved changes. They need to be saved before editing the lyrics. Save them now?':
    'Die Tag-Tabelle hat ungespeicherte Änderungen. Sie müssen vor dem Bearbeiten der Songtexte gespeichert werden. Jetzt speichern?',
  'The tag table has unsaved changes. They need to be saved before editing the cover. Save them now?':
    'Die Tag-Tabelle hat ungespeicherte Änderungen. Sie müssen vor dem Bearbeiten des Covers gespeichert werden. Jetzt speichern?',
  'The tag table has unsaved changes. They need to be saved before searching online. Save them now?':
    'Die Tag-Tabelle hat ungespeicherte Änderungen. Sie müssen vor der Online-Suche gespeichert werden. Jetzt speichern?',
  'Discard the unsaved changes and read the files again?': 'Ungespeicherte Änderungen verwerfen und die Dateien neu einlesen?',
  "The file %1 can't be renamed to %2, the file exists already.": 'Die Datei %1 kann nicht in %2 umbenannt werden, die Datei existiert bereits.',
  'Could not rename %1 to %2': '%1 konnte nicht in %2 umbenannt werden',
  'The tag table has unsaved changes. Discard them?': 'Die Tag-Tabelle hat ungespeicherte Änderungen. Verwerfen?',
  'Could not write metadata to %1: %2': 'Metadaten konnten nicht nach %1 geschrieben werden: %2',
  # Online tag sources
  'Tag sources': 'Tag-Quellen',
  'Online tag sources...': 'Online-Tag-Quellen...',
  'Source:': 'Quelle:',
  'Artist:': 'Interpret:',
  'Album:': 'Album:',
  'Search': 'Suchen',
  'Searching...': 'Suche läuft...',
  'Release': 'Veröffentlichung',
  'Country': 'Land',
  'Format': 'Format',
  'Tracks': 'Titel',
  'Label': 'Label',
  'Loading the tracks...': 'Titel werden geladen...',
  'File': 'Datei',
  'Fields to apply:': 'Zu übernehmende Felder:',
  'Apply the cover': 'Cover übernehmen',
  'Embed the cover in the files': 'Cover in die Dateien einbetten',
  'Save the cover as cover.jpg in the album directory': 'Cover als cover.jpg im Albumordner speichern',
  'Move up': 'Nach oben',
  'Move down': 'Nach unten',
  'Match by track number': 'Nach Titelnummer zuordnen',
  'Match in order': 'Der Reihe nach zuordnen',
  'Match by length': 'Nach Länge zuordnen',
  'Double click or right click a line to choose its file or track, or drag a file onto another track to swap their files.':
    'Doppelklick oder Rechtsklick auf eine Zeile, um ihre Datei oder ihren Titel zu wählen, oder eine Datei auf einen anderen Titel ziehen, um die Dateien zu tauschen.',
  'Match by title': 'Nach Titel zuordnen',
  'Assigns each file the track whose title is the title of the file or is contained in its file name, the other files get no track.':
    'Ordnet jeder Datei den Titel zu, der ihrem Titel-Tag entspricht oder in ihrem Dateinamen vorkommt, die anderen Dateien bekommen keinen Titel.',
  'Matched by title:': 'Nach Titel zugeordnet:',
  'File for this track': 'Datei für diesen Titel',
  'No file': 'Keine Datei',
  'Track for this file': 'Titel für diese Datei',
  'No track': 'Kein Titel',
  'Tracks of:': 'Titel von:',
  'All discs': 'Alle CDs',
  'Disc %1': 'CD %1',
  'Swaps the file of the selected line with the line above, also with a track without a file.':
    'Tauscht die Datei der ausgewählten Zeile mit der Zeile darüber, auch mit einem Titel ohne Datei.',
  'Swaps the file of the selected line with the line below, also with a track without a file.':
    'Tauscht die Datei der ausgewählten Zeile mit der Zeile darunter, auch mit einem Titel ohne Datei.',
  'Assigns each file the track with the same disc and track number.': 'Ordnet jeder Datei den Titel mit derselben CD- und Titelnummer zu.',
  'Assigns the files sorted by file name to the shown tracks in order.': 'Ordnet die nach Dateinamen sortierten Dateien der Reihe nach den angezeigten Titeln zu.',
  'Assigns the files to the shown tracks with the closest lengths.': 'Ordnet die Dateien den angezeigten Titeln mit der ähnlichsten Länge zu.',
  'Only the tracks of this disc are shown and assigned, for example when only the files of the second disc are selected.':
    'Nur die Titel dieser CD werden angezeigt und zugeordnet, zum Beispiel wenn nur die Dateien der zweiten CD ausgewählt sind.',
  'The selected files belong to disc %1, only its tracks are shown.': 'Die ausgewählten Dateien gehören zu CD %1, nur deren Titel werden angezeigt.',
  'Select a release first.': 'Bitte zuerst eine Veröffentlichung auswählen.',
  'Matched by track number:': 'Nach Titelnummer zugeordnet:',
  'Matched in order:': 'Der Reihe nach zugeordnet:',
  'Matched by length:': 'Nach Länge zugeordnet:',
  '%1 of %2 files have a track.': '%1 von %2 Dateien haben einen Titel.',
  'The files without a track are not changed.': 'Dateien ohne Titel werden nicht geändert.',
  'Enter an artist, an album or a title.': 'Bitte einen Interpreten, ein Album oder einen Titel eingeben.',
  'Title:': 'Titel:',
  'optional': 'optional',
  'Finds the releases containing a track with this title, for example when the release has more tracks than files are selected.':
    'Findet die Veröffentlichungen mit einem Titel dieses Namens, zum Beispiel wenn die Veröffentlichung mehr Titel hat, als Dateien ausgewählt sind.',
  'Found track': 'Gefundener Titel',
  'The file got the found track "%1".': 'Die Datei hat den gefundenen Titel „%1“ bekommen.',
  'The track with the searched title': 'Der Titel mit dem gesuchten Namen',
  'No releases found.': 'Keine Veröffentlichungen gefunden.',
  '%1 releases found.': '%1 Veröffentlichungen gefunden.',
  'Search failed: %1': 'Suche fehlgeschlagen: %1',
  'The token is stored in the system keyring.': 'Der Token wird im Schlüsselbund des Systems gespeichert.',
  'The Discogs token could not be read from the keyring: %1': 'Der Discogs-Token konnte nicht aus dem Schlüsselbund gelesen werden: %1',
  'The Discogs token could not be saved in the keyring: %1': 'Der Discogs-Token konnte nicht im Schlüsselbund gespeichert werden: %1',
  'No system keyring is available, so the Discogs token is only stored obfuscated in the settings file, not securely.': 'Kein Schlüsselbund des Systems verfügbar, der Discogs-Token wird daher nur verschleiert in der Einstellungsdatei gespeichert, nicht sicher.',
  'No system keyring is available, the token is stored obfuscated in the settings file.': 'Kein Schlüsselbund des Systems verfügbar, der Token wird verschleiert in der Einstellungsdatei gespeichert.',
  '%1 is not an image file which can be used, it must be a regular file of at most %2 MB.': '%1 ist keine verwendbare Bilddatei, es muss eine normale Datei mit höchstens %2 MB sein.',
  'Select a release.': 'Bitte eine Veröffentlichung auswählen.',
  'A Discogs personal access token is needed, it can be created on discogs.com under Settings - Developers.':
    'Ein persönlicher Discogs-Zugangstoken wird benötigt, er kann auf discogs.com unter Settings - Developers erstellt werden.',
  'Discogs token:': 'Discogs-Token:',
  'Loading the cover...': 'Cover wird geladen...',
  'Could not load the cover: %1': 'Cover konnte nicht geladen werden: %1',
  'Could not save the cover to %1': 'Cover konnte nicht nach %1 gespeichert werden',
  'Could not embed the cover in %1: %2': 'Cover konnte nicht in %1 eingebettet werden: %2',
  'The tags were applied to the tag table, press Save to write them to the files.':
    'Die Tags wurden in die Tag-Tabelle übernommen, mit Speichern werden sie in die Dateien geschrieben.',
  'No cover': 'Kein Cover',
  'Apply': 'Übernehmen',
  # Actions and export
  'Actions...': 'Aktionen...',
  'Quick action...': 'Schnellaktion...',
  'Actions': 'Aktionen',
  'Quick action': 'Schnellaktion',
  'Export as CSV...': 'Als CSV exportieren...',
  'Export as HTML...': 'Als HTML exportieren...',
  'Export': 'Export',
  'Export as CSV': 'Als CSV exportieren',
  'Export as HTML': 'Als HTML exportieren',
  'CSV, separated by semicolons (*.csv)': 'CSV, durch Semikolon getrennt (*.csv)',
  'CSV, separated by commas (*.csv)': 'CSV, durch Komma getrennt (*.csv)',
  'Tab separated (*.tsv *.txt)': 'Tabulator-getrennt (*.tsv *.txt)',
  'HTML (*.html *.htm)': 'HTML (*.html *.htm)',
  'Could not write %1: %2': '%1 konnte nicht geschrieben werden: %2',
  'Replace': 'Ersetzen',
  'Replace with regular expression': 'Ersetzen mit regulärem Ausdruck',
  'Case conversion': 'Groß-/Kleinschreibung',
  'Format value': 'Wert formatieren',
  'Remove field': 'Feld entfernen',
  'Remove extra whitespace': 'Überflüssige Leerzeichen entfernen',
  'lower case': 'kleinschreibung',
  'UPPER CASE': 'GROSSSCHREIBUNG',
  'First letter upper case': 'Erster Buchstabe groß',
  'Sentence case': 'Satzanfang groß',
  'Title Case (Each Word)': 'Jedes Wort Groß',
  'all fields': 'allen Feldern',
  'Replace "%1" with "%2" in %3': '„%1“ durch „%2“ ersetzen in %3',
  'Replace regular expression "%1" with "%2" in %3': 'Regulären Ausdruck „%1“ durch „%2“ ersetzen in %3',
  '%1: %2': '%1: %2',
  'Format %1 as "%2"': '%1 formatieren als „%2“',
  'Remove %1': '%1 entfernen',
  'Remove extra whitespace in %1': 'Überflüssige Leerzeichen entfernen in %1',
  'Artist: "feat." for featuring': 'Interpret: „feat.“ für Gastmusiker',
  'Clean up: whitespace and title case': 'Aufräumen: Leerzeichen und Groß-/Kleinschreibung',
  'Underscores to spaces': 'Unterstriche zu Leerzeichen',
  'Search:': 'Suchen:',
  'Replace with:': 'Ersetzen durch:',
  'Case sensitive': 'Groß-/Kleinschreibung beachten',
  'Case:': 'Schreibweise:',
  'Action': 'Aktion',
  'All text fields': 'Alle Textfelder',
  'Action:': 'Aktion:',
  'The regular expression is not valid: %1': 'Der reguläre Ausdruck ist ungültig: %1',
  'Groups in brackets can be used in the replacement as $1 or \\1.': 'Gruppen in Klammern können in der Ersetzung als $1 oder \\1 verwendet werden.',
  'Placeholders like %artist%, %title% and %track2% can be used.': 'Platzhalter wie %artist%, %title% und %track2% können verwendet werden.',
  'Select the field to format.': 'Bitte das zu formatierende Feld auswählen.',
  'Select the field to remove.': 'Bitte das zu entfernende Feld auswählen.',
  'Action groups (the checked groups are run in this order):': 'Aktionsgruppen (die angehakten Gruppen werden in dieser Reihenfolge ausgeführt):',
  'Actions of the group:': 'Aktionen der Gruppe:',
  'New...': 'Neu...',
  'Rename...': 'Umbenennen...',
  'Delete': 'Löschen',
  'Add...': 'Hinzufügen...',
  'Edit...': 'Bearbeiten...',
  'Run checked groups': 'Angehakte Gruppen ausführen',
  'New action group': 'Neue Aktionsgruppe',
  'Name:': 'Name:',
  'Rename action group': 'Aktionsgruppe umbenennen',
  'Delete the action group "%1"?': 'Aktionsgruppe „%1“ löschen?',
  '%1 values in %2 of %3 files will be changed.': '%1 Werte in %2 von %3 Dateien werden geändert.',
}

# Numerus forms: (singular, plural).
DE_NUMERUS = {
  'Edit %n file(s)': ('%n Datei bearbeiten', '%n Dateien bearbeiten'),
  '%n file(s)': ('%n Datei', '%n Dateien'),
  '%n selected': ('%n ausgewählt', '%n ausgewählt'),
  '%n modified, not saved yet': ('%n geändert, noch nicht gespeichert', '%n geändert, noch nicht gespeichert'),
  'Apply to %n file(s)': ('Auf %n Datei anwenden', 'Auf %n Dateien anwenden'),
  '%n file(s) exported to %1': ('%n Datei exportiert nach %1', '%n Dateien exportiert nach %1'),
  'Check the action groups to run on %n file(s).': ('Die Aktionsgruppen anhaken, die auf %n Datei ausgeführt werden sollen.', 'Die Aktionsgruppen anhaken, die auf %n Dateien ausgeführt werden sollen.'),
}


def xml_escape(text):
  return escape(text, quote=False).replace('"', '&quot;').replace("'", '&apos;')


def main():
  new_ts = ET.parse(sys.argv[1]).getroot()
  ts = open(TS_FILE, encoding='utf-8').read()
  missing = []

  for context in new_ts.findall('context'):
    name = context.find('name').text
    if name not in OWN_CONTEXTS and name not in SHARED_STRINGS:
      continue
    messages = []
    for message in context.findall('message'):
      source = message.find('source').text
      if name in SHARED_STRINGS and source not in SHARED_STRINGS[name]:
        continue
      numerus = message.get('numerus') == 'yes'
      if numerus:
        if source not in DE_NUMERUS:
          missing.append((name, source))
          continue
        forms = ''.join(f'\n        <numerusform>{xml_escape(f)}</numerusform>' for f in DE_NUMERUS[source])
        messages.append(f'    <message numerus="yes">\n      <source>{xml_escape(source)}</source>\n      <translation>{forms}\n      </translation>\n    </message>\n')
      else:
        if source not in DE:
          missing.append((name, source))
          continue
        messages.append(f'    <message>\n      <source>{xml_escape(source)}</source>\n      <translation>{xml_escape(DE[source])}</translation>\n    </message>\n')

    context_match = re.search(r'  <context>\n    <name>' + re.escape(name) + r'</name>\n(.*?)  </context>\n', ts, re.S)
    if context_match:
      body = context_match.group(1)
      new_messages = [m for m in messages if re.search(r'<source>(.*?)</source>', m).group(0) not in body]
      if not new_messages:
        continue
      insert_at = context_match.end() - len('  </context>\n')
      ts = ts[:insert_at] + ''.join(new_messages) + ts[insert_at:]
    elif messages:
      block = f'  <context>\n    <name>{name}</name>\n' + ''.join(messages) + '  </context>\n'
      insert_at = ts.rindex('</TS>')
      ts = ts[:insert_at] + block + ts[insert_at:]

  open(TS_FILE, 'w', encoding='utf-8').write(ts)

  if missing:
    print('Missing translations:')
    for name, source in missing:
      print(f'  {name}: {source!r}')
    sys.exit(1)


if __name__ == '__main__':
  main()
