# 2,9" Schwarz/Weiß/Rot aus Solum-Preisschildern

![Demo29 auf dem Panel](demo-29.jpg)

## Steckbrief

| | |
|---|---|
| Herkunft | Solum-Preisschild `EL029D3WRA` („NEWTON S-Label“, Funk im Sub-GHz-Band) |
| Aufdrucke | Flexkabel `HINK-E029A07-A1` (Panel von Holitech), Aufkleber am Panel `HE029AD2B5 / 21011-PTY` |
| Farben | Schwarz, Weiß, Rot |
| Auflösung | 384 × 168 Pixel, Querformat mit Flexkabel links (wie im Preisschild) |
| Flexkabel | 24 Pin, gleiche Belegung wie das 2,0" (siehe [boards.md](boards.md)) |
| Controller | SSD16xx-Familie (Solomon), BUSY HIGH-aktiv |
| Status `2F` | `01` |
| User-ID `2E` | `00 0C 01 22 00 50 54 59 21 0F`, darin `50 54 59` = „PTY“ wie auf dem Aufkleber |
| Temperatur `1B` | 12 Bit in 1/16 °C, nach `18 80`, `22 B1`, `20` |
| Refresh | ca. 14,5 s bei Zimmertemperatur |

Ein Datenblatt zum HINK-E029A07 gibt es nicht. Verwandte Holitech-Panels (E029A01, E029A10, E029A14) nutzen Controller aus derselben Familie. Alles hier stammt aus Messungen mit der [Diagnosefirmware](diagnose.md#4-ssd16xx-panels-29-bwr).

## Befehlsfolge

| Schritt | Befehl | Daten |
|---|---|---|
| Hardware-Reset, BUSY abwarten | | |
| Software-Reset, BUSY abwarten (ca. 5 ms) | `12` | |
| Gate-Zeilen: 384 | `01` | `7F 01 00` |
| Schreibrichtung: x und y aufsteigend | `11` | `03` |
| RAM-Fenster Source: Byte 0 bis 20 | `44` | `00 14` |
| RAM-Fenster Gate: Zeile 0 bis 383 | `45` | `00 00 7F 01` |
| Rand weiß | `3C` | `05` |
| interner Temperatursensor | `18` | `80` |
| RAM-Adresse auf 0 | `4E`, `4F` | `00`, `00 00` |
| Ebene Schwarz/Weiß | `24` | 8064 Byte |
| RAM-Adresse auf 0 | `4E`, `4F` | `00`, `00 00` |
| Ebene Rot | `26` | 8064 Byte |
| Ablauf: Temperatur und LUT aus OTP, Anzeige, Analogteil aus | `22` | `F7` |
| Refresh starten, BUSY abwarten | `20` | |
| Deep Sleep | `10` | `01` |

Die Ansteuerkurven (LUT) liegen im OTP des Controllers, es muss keine geladen werden.

## Bildformat

- zwei Ebenen mit 1 Bit pro Pixel: `24` mit 1 = weiß, 0 = schwarz; `26` mit 1 = rot
- 8 Pixel pro Byte, das erste Pixel in Bit 7
- 384 Gate-Zeilen zu je 168 Pixeln (21 Byte), zusammen 8064 Byte pro Ebene
- eine Gate-Zeile läuft entlang der **kurzen** Seite; mit dem Flexkabel links liegt die erste Gate-Zeile rechts und jede Zeile beginnt oben

`Epd29` rechnet beim Zeichnen um, sodass (0, 0) wie bei Adafruit GFX üblich oben links liegt.

Lage: Bis Dezember 2026 zeichnete `Epd29` mit dem Flexkabel rechts, also um 180° gedreht. Ein Panel mit dem Werksbild („M3 2.9" TS BWR Normal“) steht mit dem Flexkabel links richtig; die beiden Löcher mit der Aussparung liegen dann rechts. Die Lineal-Fotos unten sind noch mit dem Flexkabel rechts aufgenommen.

## So wurde das Format ermittelt

Erste Annahme war das Format des Schwestermodells EL029D2WRA (296 × 128). Das Lineal (Taste `L`) zeigte damit oben einen Streifen mit Rauschen und rechts eine graue Fläche:

![Lineal mit 128 × 296: Rauschen oben, graue Fläche rechts](lineal-29-128x296.jpg)

- Das Rauschen oben sind Sources über 128 hinaus, deren RAM nicht beschrieben war. Mit dem Gitter als Maßstab sind es zusammen etwa 168.
- Die graue Fläche rechts sind Gate-Zeilen über 296 hinaus, die gar nicht angesteuert wurden. Zusammen etwa 384.

Mit 168 × 384 füllte das Lineal die ganze Fläche, ohne Rauschen und ohne graue Ränder:

![Lineal mit 168 × 384: rotes Quadrat am Datenanfang unten links](lineal-29.jpg)

## Getestet

| Board | Ergebnis |
|---|---|
| Seengreat ESP32-C6 E-Paper Driver Board (S1 = ON, S2 = ON) | ✓ Diagnose (Erkennung, Lineal), ✓ Demo29 |
| Waveshare e-Paper ESP32 Driver Board | noch nicht getestet |
