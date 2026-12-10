# STEMPEL – Handbuch

STEMPEL ist eine Drum Machine nach dem Vorbild des roten Siegels (Rakkan), das man in der
Tuschemalerei auf das fertige Bild setzt. Das Raster ist ein Blatt Papier, jeder Schlag ein
Siegelabdruck. Bei jeder Wiederholung hat der Stempel etwas weniger Farbe: Die Schläge werden
leiser, dumpfer, brüchiger, manche fallen aus. Nachstempeln bringt sie wieder satt zurück.

## Schnellstart (Ableton Live)

1. STEMPEL auf eine MIDI-Spur laden.
2. Play drücken – STEMPEL läuft mit dem Transport von Live. Jeder Start beginnt mit frisch eingefärbten Stempeln.
3. Im Raster klicken: Abdruck setzen oder entfernen. Rechtsklick oder Shift-Klick: Akzent. Ziehen: mehrere Felder.
4. Zuhören, wie der Beat verblasst. Die rote Stempeltaste links (oder **ALLES NACHSTEMPELN**) färbt neu ein.

## Das Blatt

Pro Zeile eine Spur:

- **Nummer und Material** – Klick wählt die Spur (rechts bearbeiten), Doppelklick spielt sie einmal.
- **Stempel-Symbol** – nachstempeln. Es drückt sich kurz nieder.
- **16 Felder** – die Abdrücke. Jeder zeigt, mit wie viel Farbe er zuletzt gedruckt wurde:
  satt, fleckig, nur noch Spuren. Ein ausgefallener Schlag bleibt als Geisterabdruck stehen.
  Felder hinter der Spurlänge sind schraffiert.
- **FARBE** – wie viel Farbe noch am Stempel ist. Klick = nachstempeln.

Der grüne Strich zeigt den aktuellen Schritt jeder Spur (bei verschiedenen Längen laufen die Spuren auseinander).

## Rechts: die gewählte Spur

**STIMME** – der Klang (Physical Modeling):
- **Material**: Holz, Stein, Papier, Filz, Metall – worauf gestempelt wird
- **Stempel**: Holz (fest), Stein (hart, hell), Gummi (weich, rund, kleiner Nachprall)
- **Tonhöhe, Abklingen, Lautstärke, Panorama**
- **Ausgang**: *Summe* (mit Sättigung, Kompressor, Raum) oder *einzeln* (trocken auf den eigenen Ausgang „Stimme n“)
- **Vorhören**: die Stimme einmal frisch gestempelt

**SPUR** – der Sequencer:
- **Länge**: 1–16 Schritte (Polymetrik)
- **Farbmenge**: wie satt ein frisch eingefärbter Stempel druckt
- **Abnutzung**: wie viel Farbe pro Durchlauf verloren geht (verteilt auf die Abdrücke des Durchlaufs)
- **Takte**: das n für „alle n Takte“ und „Zufall“
- **Nachstempeln**: *von Hand / MIDI*, *alle n Takte*, *Zufall* (im Schnitt einmal in n Takten), *wenn leer*
- **Stumm**

Taste und MIDI-Noten zum Nachstempeln wirken in jedem Modus.

## Unten

**ABNUTZUNG** – was ein blasser Abdruck tut (gilt für alle Spuren):
Lautstärke (leiser), Helligkeit (dumpfer), Aussetzer (fällt aus, wird brüchig), Verwischen (kommt bis 35 ms später).

**TAKT & BUS** – Swing, Sättigung, Kompressor, Raum, Pegel (mit sanftem Schutzbegrenzer).

## Muster

Acht Speicherplätze (1–8). Klick wechselt; während der Wiedergabe beim nächsten Takt (der Platz blinkt so lange).
Rechtsklick: leeren oder das aktuelle Muster hierher kopieren. Ein kleiner roter Punkt zeigt belegte Plätze.
Alle Muster werden im Projekt gespeichert. Die Spurlängen gehören zur Spur, nicht zum Muster.

**Muster behalten**: Presets wechseln dann nur die Klänge und Einstellungen, deine Muster bleiben.

## MIDI (Notennamen wie in Ableton, C3 = 60)

| Noten | Nummer | Wirkung |
|---|---|---|
| C1 – G1 | 36 – 43 | Stimme 1 – 8 spielen (mit der aktuellen Farbe der Spur) |
| C2 – G2 | 48 – 55 | Spur 1 – 8 nachstempeln |
| G#2 | 56 | alles nachstempeln |
| C3 – G3 | 60 – 67 | Muster 1 – 8 (beim nächsten Takt) |
| Program Change | 0 – 7 | Muster 1 – 8 |

So lässt sich das Nachstempeln aus einem Clip steuern – oder live von einem Pad.

## Einzelausgänge in Ableton

1. Bei der Stimme **Ausgang → einzeln** wählen.
2. Neue Audiospur anlegen, *Audio From*: die STEMPEL-Spur, darunter **Stimme n**, Monitor auf *In*.

Die Stimme kommt dort trocken an (ohne Sättigung, Kompressor, Raum) und fehlt in der Summe.

## Standalone

Ohne DAW startet **LAUF** den eigenen Takt; das Tempo stellst du daneben ein.

## Presets by trockenmoos

*Gestempelt*: Erster Abdruck, Rakkan, Druckerei, Tuschbeat ·
*Verblassen*: Verblasster Druck (nur von Hand), Letzte Farbe, Zufallsstempel, Brüchig, Polymeter-Siegel ·
*Materialien*: Holzschnitt, Steinbruch, Papierwerkstatt, Filzpantoffel, Schmiede, Moosboden
