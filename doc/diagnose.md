# Diagnose: Panel erkennen und prüfen

Die Diagnosefirmware in [extras/diagnose](../extras/diagnose/) zeigt, ob ein Solum-Panel antwortet, ob es das bekannte 2,0"-BWRY oder ein SSD16xx-Panel ist und ob es noch ein sauberes Bild zeigt. Sie läuft ohne die Bibliothek und wird über den seriellen Monitor mit 115200 Baud bedient, eine Taste pro Befehl.

## 1. Flashen

| Board | Schalter | fertige Firmware (Adresse `0x0`) | PlatformIO |
|---|---|---|---|
| Waveshare e-Paper ESP32 Driver Board | 1 = **B**, 2 = **ON** | `bin/diagnose-waveshare-esp32.bin` | `pio run -e esp32dev -t upload` |
| Seengreat ESP32-C6 E-Paper Driver Board | S1 = **ON**, S2 = **ON** | `bin/diagnose-seengreat-esp32c6.bin` | `pio run -e esp32c6 -t upload` |

Ohne Entwicklungsumgebung geht es im Browser (Chrome, Edge) mit [ESPConnect](https://thelastoutpostworkshop.github.io/ESPConnect/):

1. **Connect**, Port wählen.
2. **Flash** → **Flash Firmware**, passende `.bin` laden, Offset `0x0`, flashen.
3. **Console** öffnen, 115200 Baud.
4. Befehle als einzelne Zeichen senden, zuerst `h` und `i`.

Verliert der C6 beim Öffnen der Konsole die Verbindung: **Disconnect**, USB kurz abziehen und ein einfaches Terminal nehmen, z. B. [Serial Terminal](https://googlechromelabs.github.io/serial-terminal/).

## 2. Panel erkennen (nur lesend)

| Taste | Funktion |
|---|---|
| `i` | Chip-ID (`0x70`) und Temperatur (`0x40`) |
| `b` | BUSY-Leitung prüfen |
| `x` | Lesescan ausgewählter Befehle |

`48 01 01` ist das 2,0"-BWRY, `4C 06 02` das 3,5"-BWRY. Eine andere Antwort heißt: anderes Panel, Ausgabe von `i`, `b` und `x` sichern und erst dann schreibende Befehle probieren.

## 3. Testbilder (2,0" und 3,5")

Beide Panels nutzen dieselbe Befehlsfolge und 2 Bit pro Pixel. Die Größe der Testbilder wählt `g`, nach dem Start ist sie 200 × 152 (2,0").

| Taste | Bild |
|---|---|
| `g` | Größe umschalten: 200 × 152 (2,0"), 240 × 480 (3,5"), 224 × 480, 384 × 184 |
| `k` | zusätzlich die Auflösung mit `0x61` senden, an/aus (bisher nie nötig) |
| `t` | vier Balken: schwarz, weiß, gelb, rot |
| `l` | Lineal: schwarz alle 10 px, rot alle 50 px, gelbes Quadrat am Datenanfang |
| `e` | Ränder: erste und letzte 8 px jeder Zeile rot, erste und letzte 8 Zeilen gelb, Kreuz in der Mitte |
| `w`, `s`, `r`, `y` | ganze Fläche weiß, schwarz, rot, gelb |
| `c` | Reinigen: 2 Runden schwarz, rot, gelb, weiß |

Die Testbilder laufen nur, wenn die Chip-ID `48 01 01` (2,0") oder `4C 06 02` (3,5") ist. Sonst meldet die Firmware „Abbruch, Hochspannung bleibt aus“. `u` schaltet die Prüfung für unbekannte Panels ab, auf eigenes Risiko, ein zweites `u` wieder an.

Ein Bild dauert beim 2,0" etwa 23 Sekunden, beim 3,5" etwa 85 Sekunden. Bleibt nach dem Flackern das alte Bild stehen, hat der Controller die herstellerspezifischen Befehle nicht angenommen, siehe [panel-2.0-zoll.md](panel-2.0-zoll.md#befehlsfolge).

Bei unbekannter Größe hilft das Lineal: Ist die Zeilenlänge falsch, zerfallen die Linien in Stufen, und am Versatz lässt sich die echte Länge ablesen. Wie das beim 3,5" lief, steht in [panel-3.5-zoll.md](panel-3.5-zoll.md#so-wurde-das-format-ermittelt).

## 4. SSD16xx-Panels (2,9" BWR)

Das 2,9" EL029D3WRA (Panel HINK-E029A07-A1) hat einen Controller aus der SSD16xx-Familie und **384 × 168** Pixel in Schwarz, Weiß und Rot. Die Bilddaten beginnen unten links, wenn das Flexkabel rechts liegt, eine Datenzeile (168 px, 21 Byte) läuft entlang der kurzen Seite. Der Befehlssatz ist ein anderer als beim 2,0", BUSY ist hier HIGH-aktiv. Die Tasten sind Großbuchstaben, nur `d` ist klein.

| Taste | Funktion |
|---|---|
| `d` | erkennen: Software-Reset (BUSY-Zeiten), Status `0x2F`, User-ID `0x2E`, OTP-Optionen `0x2D`, Temperatur `0x1B` |
| `T` | drei Balken entlang der langen Seite: schwarz, weiß, rot |
| `L` | Lineal: schwarz alle 10 px, rot alle 50 px, rotes Quadrat am Datenanfang |
| `W`, `S`, `R` | ganze Fläche weiß, schwarz, rot |
| `C` | Reinigen: 2 Runden schwarz, rot, weiß |

`d` steuert das Panel nicht an, es lädt nur den Temperaturwert. Alle SSD-Befehle prüfen vorher die 0x70-ID und brechen beim 2,0" und 3,5" ab, weil `0x12` dort den Refresh auslöst. Die Bilder (`T`, `L`, `W`, `S`, `R`, `C`) laufen außerdem nur, wenn die User-ID „PTY“ enthält. `u` schaltet diese Prüfung ab, auf eigenes Risiko.

Bei `d` zeigt ein SSD16xx kurz BUSY = 1 nach dem Software-Reset und eine plausible Temperatur. Das EL029D3WRA liefert Status `01` und eine User-ID mit `50 54 59` („PTY“, wie auf dem Aufkleber am Panel). Ein Bild dauert etwa 15 Sekunden. Steht beim Testbild nur ein Teil oder ein verschobenes Bild, stimmt die Geometrie nicht (`SW`/`SH` in `main.cpp`).

![Lineal L auf dem 2,9"-Panel, Flexkabel rechts](lineal-29.jpg)

## Neue .bin bauen

Nach Änderungen an `extras/diagnose/src/main.cpp`: `extras/diagnose/make-bin.sh`, dann die beiden `.bin` mit committen.
