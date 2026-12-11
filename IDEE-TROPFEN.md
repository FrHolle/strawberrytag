# Frei geformter Miniplayer („Tropfen“) und vertikaler Analyzer („Spiegelsäule“) – verworfen, Erkenntnisse

Stand: 2026-12-11, auf `master` bfc3ac795 (tag4.4.2). Beides war gebaut und stumm getestet, wurde dann
verworfen und nie committet. Übernommen wurde nur das runde, sich drehende Cover als Option des
normalen Miniplayers.

Inhalt dieses Ordners:
- `tropfen-und-spiegelsaeule.patch`: die vollständige Umsetzung (Code, Übersetzungen, Doku), gegen
  bfc3ac795. Einspielen mit `git apply releases/idee-freie-miniplayer-form/tropfen-und-spiegelsaeule.patch`
  im Repo, auf neuerem Stand ggf. mit `git apply -3`.
- Screenshots: `d2_cmp.png` (Tropfen deckend und transparent mit Moodbar-Farben), `d3_cmp.png`
  (Songtext im Bauch, klein ohne Knöpfe), `d4_a.png` (Tropfen neben dem Rechteck im Hochformat),
  `d4_b.png` (Rückfall aufs Rechteck im Querformat), `spin.png` (drehendes Cover),
  `spiegelsaeule.png`, `fehler-zurueck-auf-rechteck.png` (siehe offener Fehler unten).

## Tropfen: Aufbau

- Form aus einem Kreis oben (Kopf, Radius `min(0,64 · halbe Breite, 0,2 · Höhe)`), der unteren Hälfte
  einer Ellipse unten (Bauch, halbe Höhe `min(1,1 · halbe Breite, 0,3 · Höhe)`) und zwei Bézier-Kurven
  als Seiten. Die Kurven verlassen den Kopf und erreichen den Bauch senkrecht, so hat der Umriss keine
  Ecken. Ein Kopf von 0,8 der Bauchbreite wirkte wie eine Flasche, 0,64 wie ein Tropfen.
- Fenster mit `WA_TranslucentBackground` (hatte der Miniplayer schon), Umriss als `QPainterPath` in
  der Fensterfarbe gefüllt, Rand als Lichtsaum (Verlauf Hervorhebungsfarbe → Schatten, 2 px).
- Klicks neben der Form durchlassen: `setMask(QBitmap)`, die Bitmap aus dem Pfad mit 4 px Stift
  gezeichnet, damit die weiche Kante nicht abgeschnitten wird. Unter Cinnamon mit Compositor glatt;
  ohne Compositor wäre der Rand hart (nicht getestet).
- Platzierung: `main_layout_->setEnabled(false)` und alles per Hand in `LayoutDrop()` setzen; im
  Rechteck die Layouts wieder einschalten und `activate()`.
- Breite einer Zeile im Umriss: Polygon aus `path.toFillPolygon()` und die Schnittpunkte mit der
  Waagerechten suchen (`DropHalfWidthAt`). Damit wurden Text im Hals und Knöpfe am Rand platziert.
- Analyzer und Songtext im Bauch mit `setMask()` auf den Umriss zugeschnitten (Region aus dem Polygon,
  in Widget-Koordinaten verschoben). Treppchen am Rand fallen bei Balken nicht auf.
- Knöpfe als „Perlen“: die drei `QToolButton`s aus dem Knopf-Layout herausgenommen, direkt ans
  Fenster gehängt, rund per Stylesheet (`border-radius`, halbdeckende Knopffarbe, Rand in der
  Hervorhebungsfarbe). Zurück ins Layout: `addWidget()` und danach `show()`, weil das Umhängen
  versteckt.
- Wird das Fenster breiter als hoch, gilt das Rechteck; beim Wählen des Tropfens in einem breiten
  Fenster auf 220×520 stellen.

## Tropfen: Lehren aus dem Test

- Kein Glanz-Verlauf über die ganze Form: Der Analyzer malt seinen Hintergrund einfarbig, dort, wo er
  beginnt, entsteht sonst eine sichtbare Kante.
- Wunsch des Nutzers: Der Analyzer soll den ganzen Bauch füllen, auch die untere Perle liegt über ihm
  (nicht darüber aufhören lassen).
- **Offener Fehler:** Zurück auf „Rechteck“ wurde das Cover eckig, das Fenster blieb aber sichtbar
  ein Tropfen. `xwininfo -shape` meldete danach keine Form mehr, `clearMask()` hatte also gewirkt.
  Die Flächen außerhalb des alten Umrisses wurden nur nicht neu gezeichnet und blieben durchsichtig.
  Ansätze für später: nach `clearMask()` das ganze Fenster neu zeichnen lassen (`repaint()`,
  ggf. erst im nächsten Event-Durchlauf), oder das Fenster kurz verstecken und wieder zeigen.

## Spiegelsäule (`MirrorColumnAnalyzer`)

- Frequenzbänder als waagerechte Balken übereinander, Bass unten, Höhen oben, symmetrisch von einer
  Mittellinie nach links und rechts, mit Spitzenmarken (0,35 s halten, dann fallen mit 2,5/s²),
  Balken fallen mit 1,6 halben Breiten pro Sekunde.
- 6 bis 64 Bänder je nach Höhe (Zeilenhöhe 5 px inkl. Lücke), logarithmisch über das Spektrum einer
  512er-FHT verteilt; schmale Bänder interpolieren, breite nehmen das lauteste Fach. Höhen um
  `1 + 2·t` angehoben, sonst bewegt sich die obere Hälfte kaum. Pegel wie im Boom-Analyzer
  `log10(v·256) / (log10(256)·1,05)`.
- Farben: aus der Hervorhebungsfarbe, Bass etwas wärmer, Höhen etwas kühler (±30° Farbton), Mitte
  dunkel, Spitzen hell; auf hellem Hintergrund umgekehrt. Mit Moodbar-Farben über `FollowMoodColor`
  und `DrawLayerWithBloom` (Balken auf einer durchsichtigen Ebene, dann Leuchten).
- Durchsichtiger Hintergrund: Leinwand jedes Bild mit `fill()` neu füllen (ersetzt die Pixel), dann
  bleiben keine alten Balken stehen.
- Ergebnis: in schmalen, hohen Flächen sehr schön, im breiten Analyzer des Hauptfensters nur ein
  ruhiger Pegelstreifen. Passte zum Hochformat-Layout ab tag4.4.1.

## Getestet wurde so

Kopie von `build/strawberry` mit leerem `portable` daneben, Einstellungen vorab in
`portable/config/strawberry/strawberry.conf`, eigene stumme Senke
(`pactl load-module module-null-sink sink_name=…`, Start mit `PULSE_SINK=…`, Prüfung mit
`pactl list short sink-inputs`), 16-Bit-FLAC-Testtöne aus `gst-launch-1.0 audiotestsrc`, Fenster über
`xdotool search --onlyvisible --pid` und den genauen Titel, Screenshots mit
`import -window root -crop … +repage` (ohne `+repage` schneidet ein späteres `-crop` falsch).
Menüs lassen sich mit `xdotool mousemove … click 3` öffnen und per Klick auf Koordinaten bedienen.

