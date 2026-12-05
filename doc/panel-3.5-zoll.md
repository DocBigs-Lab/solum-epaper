# 3,5" Schwarz/Weiß/Gelb/Rot aus Solum-Preisschildern

![Randbild aus der Diagnose (Taste e), Flexkabel oben](raender-35.jpg)

*Randbild aus der Diagnose: Die ersten und letzten 8 Zeilen sind gelb und sichtbar. Die ersten und letzten 8 Pixel jeder Zeile wären rot, sie liegen unter dem Rahmen.*

## Steckbrief

| | |
|---|---|
| Herkunft | Solum-Preisschild „3.5 GR“, Modell `ELM35R8C4C` (gebaut 2026.01) |
| Aufdrucke | Flexkabel `FPC-5300`, Panel `EPG0345RYU530F1HP-…` |
| Farben | Schwarz, Weiß, Gelb, Rot |
| Auflösung | 480 × 224 Pixel sichtbar, Speicher 480 Zeilen zu 240 Pixeln |
| Flexkabel | 24 Pin, gleiche Belegung wie das 2,0" (siehe [boards.md](boards.md)) |
| Antwort auf `0x70` | `4C 06 02` |
| Status `0x71` | `03 40` im Ruhezustand |
| Temperatur `0x40` | `D9 00`, ohne erkennbare Bedeutung |
| BUSY | LOW = beschäftigt, nach dem Reset ca. 13 ms LOW |
| Refresh | ca. 85 s bei Zimmertemperatur |

![Demo35 auf dem Panel](demo-35.jpg)

Ein Datenblatt gibt es nicht. Alles hier stammt aus Messungen mit der [Diagnosefirmware](diagnose.md).

## Befehlsfolge

Dieselbe wie beim 2,0", ohne Änderung (siehe [panel-2.0-zoll.md](panel-2.0-zoll.md#befehlsfolge)):

| Schritt | Befehl | Daten |
|---|---|---|
| Hardware-Reset, BUSY abwarten | | |
| herstellerspezifisch | `4D` | `55` |
| herstellerspezifisch | `F3` | `0A` |
| herstellerspezifisch | `31` | `00` |
| Booster | `06` | `E5 35 3C` |
| Rand/VCOM-Intervall | `50` | `57` |
| Panel-Einstellung | `00` | `07 09` plus ein Dummy-Byte `00` |
| Bilddaten | `10` | 28 800 Byte, Format siehe unten |
| Power ON, BUSY abwarten | `04` | |
| Refresh, BUSY abwarten (ca. 85 s) | `12` | |
| Power OFF | `02` | |

Eine Auflösung (`61`) wird nicht gesendet, der Controller kennt die Größe selbst. Wichtig ist ein langer Timeout: Bricht man den Refresh nach 60 s mit Power OFF ab, fehlt Rot, Gelb ist dann schon fertig.

## Bildformat

- 2 Bit pro Pixel, alles in `10`: `00` schwarz, `01` weiß, `10` gelb, `11` rot
- 4 Pixel pro Byte, das erste Pixel in Bit 7–6
- 480 Zeilen zu je 240 Pixeln (60 Byte), zusammen 28 800 Byte
- eine Zeile läuft entlang der **kurzen** Seite; die erste Zeile liegt am Flexkabel
- von den 240 Pixeln einer Zeile sind nur 8 bis 231 sichtbar (224 Pixel), je 8 liegen unter dem Rahmen

Mit dem Flexkabel links (Querformat) beginnt jede Zeile oben, die Zeilen laufen von links nach rechts. `Epd35` rechnet beim Zeichnen um, sodass (0, 0) wie bei Adafruit GFX üblich oben links liegt und die unsichtbaren Pixel weiß bleiben.

## So wurde das Format ermittelt

1. Der erste Versuch mit 384 × 184 und der Befehlsfolge des 2,0" brachte ein Bild, also passt die Befehlsfolge. Die Linien des Lineals zerfielen aber in Stufen, unten lagen gelbe Striche an fünf gleichmäßig verteilten Stellen, oben blieb Rauschen:

   ![Lineal mit 384 × 184: Stufen und gelbe Striche](lineal-35-384x184.jpg)

   Eine schwarze Datenzeile mit 384 Pixeln füllte eine Panelzeile ganz und die nächste zu 60 %. 384 = 240 + 144, und 144 von 240 sind 60 %. Jede Datenzeile beginnt damit um 144 Pixel versetzt, daher die fünf Positionen der gelben Striche. Eine Panelzeile hat also 240 Pixel.

2. Das Lineal mit 240 × 480 war gerade und ohne Rauschen. Vom gelben 24-px-Quadrat am Datenanfang waren nur etwa 17 px zu sehen:

   ![Lineal mit 240 × 480, Flexkabel links](lineal-35.jpg)

   Die roten Linien fehlen hier, weil die Diagnose damals nach 60 s abbrach, während das Panel 85 s braucht.

3. Das Randbild (Foto oben) zeigt: Alle 480 Zeilen sind sichtbar, von jeder Zeile aber nur die mittleren 224 Pixel. Das passt zu den 480 × 224, die Solum für das 3,5" angibt.

## Getestet

| Board | Ergebnis |
|---|---|
| Seengreat ESP32-C6 E-Paper Driver Board (S1 = ON, S2 = ON) | ✓ Diagnose (Erkennung, Lineal, Ränder), ✓ Demo35 (alle vier Farben) |
| Waveshare e-Paper ESP32 Driver Board | noch nicht getestet |
