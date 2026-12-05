<p align="center">
  <a href="https://docbigs-lab.de">
    <img src="doc/docbigslab_logo.svg" alt="DocBigsLab Logo" width="200">
  </a>
</p>
<p align="center">
  <a href="https://docbigs-lab.de">https://docbigs-lab.de</a>
</p>


# solum-epaper

Bibliothek `SolumEpaper` für E-Paper-Panels aus Solum-Preisschildern, für ESP32 und Adafruit GFX, dazu eine [ESPHome-Komponente](#esphome) für Home Assistant. Panels: 2,0" und 3,5" in Schwarz/Weiß/Gelb/Rot, 2,9" in Schwarz/Weiß/Rot.

*Library for e-paper panels from SOLUM shelf labels on ESP32, based on Adafruit GFX. Panels: 2.0" black/white/yellow/red (EL020L8C4C, FPC-8161, 200x152) 2.9" black/white/red (EL029D3WRA, HINK-E029A07-A1, 384x168) and 3.5" black/white/yellow/red (ELM35R8C4C, FPC-5300, 480x224). Also an ESPHome external component (`solum_epaper`) for Home Assistant, with LVGL support. Documentation is in German.*

![Die drei Panels mit den Demos: 2,9", 2,0" und 3,5"](doc/uebersicht.jpg)

## Welches Panel habe ich?

| | 2,0" BWRY | 2,9" BWR | 3,5" BWRY |
|---|---|---|---|
| Schild | Solum `EL020L8C4C` | Solum `EL029D3WRA` | Solum `ELM35R8C4C` („3.5 GR“) |
| Aufdruck Flexkabel | `FPC-8161` | `HINK-E029A07-A1` | `FPC-5300` |
| Farben | Schwarz, Weiß, Gelb, Rot | Schwarz, Weiß, Rot | Schwarz, Weiß, Gelb, Rot |
| Auflösung | 200 × 152 | 384 × 168 | 480 × 224 |
| Erkennung (Diagnose) | `i`: `0x70` = `48 01 01` | `d`: User-ID mit „PTY“ | `i`: `0x70` = `4C 06 02` |
| Klasse | `Epd20` | `Epd29` | `Epd35` |
| ESPHome `model` | `2.0in` | `2.9in` | `3.5in` |
| Refresh | ca. 22 s | ca. 15–19 s (je nach Temperatur) | ca. 85 s |
| Details | [doc/panel-2.0-zoll.md](doc/panel-2.0-zoll.md) | [doc/panel-2.9-zoll.md](doc/panel-2.9-zoll.md) | [doc/panel-3.5-zoll.md](doc/panel-3.5-zoll.md) |

Das 2,0" und das 3,5" verstehen nicht den üblichen UC8151-Ablauf. Sie brauchen drei herstellerspezifische Befehle und erwarten das Bild mit 2 Bit pro Pixel. Mit GxEPD2 und ähnlichen Bibliotheken laufen sie deshalb nicht. Das 2,9" hat einen Controller aus der SSD16xx-Familie mit zwei Bildebenen (Schwarz/Weiß und Rot), die Ansteuerkurven liegen im Controller.

Bei einem unbekannten Panel hilft die [Diagnosefirmware](extras/diagnose/). Sie liegt für beide Boards auch fertig als `.bin` bei und lässt sich ohne Entwicklungsumgebung im Browser flashen, siehe [doc/diagnose.md](doc/diagnose.md).

## Boards

| | Waveshare e-Paper ESP32 Driver Board | Seengreat ESP32-C6 E-Paper Driver Board |
|---|---|---|
| Schalter | 1 = **B**, 2 = **ON** | S1 = **ON**, S2 = **ON** |
| Pins im Code | `EpdPins` (Standard) | `epdPinsSeengreatC6()` |
| PlatformIO-Umgebung | `esp32dev` | `esp32c6` |
| mit dem 2,0" getestet | ✓ Demo20, ESPHome: Demo, Home Assistant, LVGL | ✓ Diagnose, Demo20, ESPHome: Demo |
| mit dem 2,9" getestet | ✓ Demo29, ESPHome: Demo | ✓ Diagnose, Demo29, ESPHome: Demo |
| mit dem 3,5" getestet | ✓ Demo35, ESPHome: Demo | ✓ Diagnose, Demo35, ESPHome: Demo |

Pins, Schalter und Flexkabel-Belegung: [doc/boards.md](doc/boards.md). Die ESPHome-Komponente sendet dieselben Befehle wie die Arduino-Treiber (siehe [extras/trace/](extras/trace/)).

## Wichtig: Strom nicht während des Bildaufbaus trennen

Solange das Panel ein Bild aufbaut (je nach Panel 15 bis 85 s), weder USB abziehen noch die Versorgung trennen und auch das Flexkabel nicht ziehen. Bei den verwandten SES-imagotag-Panels ist nach einem solchen Abbruch ein Panel dauerhaft ausgefallen. Die ESPHome-Komponente fängt Neustarts ab (OTA-Update, Neustart aus Home Assistant, Deep Sleep): Ein laufender Refresh wird erst zu Ende geführt. Gegen das Trennen der Stromversorgung hilft das nicht.

## Hochspannung nur bei erkanntem Panel

Bevor die Bibliothek oder ESPHome ein Panel einschaltet, lesen sie seine Kennung: beim 2,0" und 3,5" die Chip-ID (Antwort auf `0x70`), beim 2,9" die User-ID mit „PTY“ (siehe [Welches Panel habe ich?](#welches-panel-habe-ich)). Passt sie nicht zum gewählten Panel, gibt es keinen Bildaufbau, die Hochspannung bleibt aus. Das schützt vor einem falsch eingestellten Panel oder einem Wechsel des Panels ohne neue Firmware.

- Bibliothek: `begin()` liefert `false` und `idOk()` ist `false`. `display()` sendet dann nichts und liefert `false`.
- ESPHome: Die Komponente meldet „Panel passt nicht zum Modell“ und bleibt gesperrt (im Log als `FAILED`), bis ein passendes Panel dran ist und das Gerät neu startet.
- [Diagnosefirmware](doc/diagnose.md): Testbilder nur bei passender Kennung.

Notausgang für unbekannte Varianten, auf eigenes Risiko: `epd.skipIdCheck()` vor `begin()` bzw. `skip_id_check: true` in ESPHome. Die User-ID des 2,9" ist keine Typkennung des Herstellers. Ein anderes Exemplar desselben Panels könnte dort etwas anderes stehen haben, dann hilft der Notausgang.

## Einbinden (PlatformIO)

```ini
lib_deps =
    docbigs-lab/SolumEpaper@^0.2.0
```

Die Bibliothek steht in der [PlatformIO-Registry](https://registry.platformio.org/libraries/docbigs-lab/SolumEpaper). Alternativ direkt von GitHub: `https://github.com/DocBigs-Lab/solum-epaper#v0.2.0`

```cpp
#include <Epd20.h>

Epd20 epd;                          // Waveshare; Seengreat: Epd20 epd(epdPinsSeengreatC6());

void setup() {
    if (!epd.begin()) return;       // false: Panel nicht erkannt oder kein Speicher
    epd.fillScreen(EPD_WHITE);
    epd.fillRect(0, 0, 200, 26, EPD_RED);
    epd.fillCircle(100, 90, 30, EPD_YELLOW);
    epd.setTextColor(EPD_BLACK);
    epd.setCursor(10, 140);
    epd.print("Hallo");
    epd.display();                  // ca. 22 s
}
```

Farben: `EPD_WHITE`, `EPD_BLACK`, `EPD_RED`, `EPD_YELLOW`. Alles von Adafruit GFX funktioniert, auch `setRotation()`. `begin()` liest die Chip-ID, `chipId()` liefert sie, `idOk()` meldet, ob sie passt ([Hochspannung nur bei erkanntem Panel](#hochspannung-nur-bei-erkanntem-panel)). `readChipId()` liest sie neu, `lastRefreshMs()` liefert die Dauer des letzten Refresh.

Das 2,9" geht genauso mit `#include <Epd29.h>` und `Epd29 epd;` (384 × 168, ca. 15 s). Gelb gibt es dort nicht, `EPD_YELLOW` wird weiß gezeichnet. `begin()` liest die 10 Byte User-ID des Controllers und prüft sie auf „PTY“, `userId()` liefert sie, `readUserId()` liest sie neu.

Das 3,5" geht mit `#include <Epd35.h>` und `Epd35 epd;` (480 × 224, alle vier Farben). Ein Refresh dauert dort ca. 85 s, die Chip-ID ist `0x4C0602`.

## Demo

[examples/Demo20](examples/Demo20/), [examples/Demo29](examples/Demo29/) und [examples/Demo35](examples/Demo35/) zeichnen Kopfzeile, DocBigsLab-Logo und Farbfelder, dazu die Adresse dieses Repos mit QR-Code (Fotos unten). Demo29 und Demo35 zeigen außerdem Formen. Über den seriellen Monitor: `d` zeichnet neu, `c` reinigt das Panel (2 Runden mit allen Farben des Panels).

```sh
cd examples/Demo20                  # oder Demo29, Demo35
pio run -e esp32c6 -t upload -t monitor
```

![Demo20 auf dem 2,0"-Panel](doc/demo-20.jpg)

![Demo29 auf dem 2,9"-Panel](doc/demo-29.jpg)

![Demo35 auf dem 3,5"-Panel](doc/demo-35.jpg)

## ESPHome

Die Komponente `solum_epaper` macht die Panels zu einem normalen ESPHome-Display: zeichnen mit `lambda`, mit `pages` oder mit [LVGL](https://esphome.io/components/lvgl/). Der Bildaufbau blockiert nicht, WLAN und API bleiben während des Refresh erreichbar. Sie nutzt nur die GPIO-Schnittstelle von ESPHome, braucht also kein bestimmtes Framework. Getestet ist sie mit ESP-IDF (Standard von ESPHome) auf beiden Boards. Für das Seengreat-Board unter `esp32:` `board: esp32-c6-devkitc-1` und `flash_size: 4MB` eintragen.

| Demo | Home Assistant | LVGL |
|---|---|---|
| ![ESPHome-Demo auf dem 2,0"](doc/esphome-20.jpg) | ![Home-Assistant-Beispiel auf dem 2,0"](doc/esphome-20-ha.jpg) | ![LVGL-Beispiel auf dem 2,0"](doc/esphome-20-lvgl.jpg) |

![ESPHome-Demo auf dem 3,5"](doc/esphome-35.jpg)

![ESPHome-Demo auf dem 2,9"](doc/esphome-29.jpg)

```yaml
external_components:
  - source: github://DocBigs-Lab/solum-epaper
    components: [solum_epaper]

display:
  - platform: solum_epaper
    id: epaper
    model: 2.0in              # 2.0in, 2.9in oder 3.5in
    clk_pin: GPIO13           # Waveshare-Board; Seengreat C6: GPIO5
    mosi_pin: GPIO14          #                                GPIO4
    cs_pin: GPIO15            #                                GPIO7
    dc_pin: GPIO27            #                                GPIO3
    reset_pin: GPIO26         #                                GPIO6
    busy_pin: GPIO25          #                                GPIO2
    update_interval: 15min    # Standard; mindestens 60 s
    lambda: |-
      it.print(10, 10, id(meine_schrift), Color(255, 255, 0), "Hallo");   # gelb
    on_refresh_done:          # optional, ok = false bei BUSY-Timeout
      - logger.log: "Bild fertig"
```

- **Farben:** Jede Farbe wird zur nächsten der vier Panelfarben (Schwarz, Weiß, Rot, Gelb). Grau wird je nach Helligkeit schwarz oder weiß, Orange gelb. Das 2,9" hat kein Gelb, Gelb wird dort weiß.
- **Ohne `lambda` und `pages`** zeigt das Display das Testbild von ESPHome. Mit LVGL zeichnet LVGL; `update_interval` ist dann standardmäßig `never`, weil LVGL den Refresh selbst anstößt.
- **LVGL:** Jede sichtbare Änderung löst einen vollen Refresh aus. Werte deshalb gesammelt setzen und `update_when_display_idle: true` verwenden, siehe [LVGL-Beispiel](examples/ESPHome20/solum-epaper-20-lvgl.yaml).
- **Neustart während des Refresh** (OTA-Update, Neustart aus Home Assistant, Deep Sleep): Werden noch Bilddaten gesendet, bricht die Komponente ab, bevor das Panel etwas anzeigt. Läuft der Refresh schon, wird er zu Ende geführt. Ein OTA-Update wartet dann bis zu 85 s (3,5").
- **Falsches Panel:** Passt die Kennung nicht zu `model`, bleibt die Komponente gesperrt, ohne Bildaufbau. `skip_id_check: true` schaltet die Prüfung ab, auf eigenes Risiko ([Hochspannung nur bei erkanntem Panel](#hochspannung-nur-bei-erkanntem-panel)).
- **Im Code:** `id(epaper).is_refreshing()`, `id(epaper).last_refresh_ms()`, `id(epaper).chip_id()` (Antwort auf `0x70`, beim 2,9" 0).

| Beispiel | 2,0" | 2,9" | 3,5" |
|---|---|---|---|
| Demo (vier Farben, QR-Code) | [solum-epaper-20.yaml](examples/ESPHome20/solum-epaper-20.yaml) | [solum-epaper-29.yaml](examples/ESPHome29/solum-epaper-29.yaml) | [solum-epaper-35.yaml](examples/ESPHome35/solum-epaper-35.yaml) |
| Wetter und Raumklima aus Home Assistant | [solum-epaper-20-ha.yaml](examples/ESPHome20/solum-epaper-20-ha.yaml) | | |
| dasselbe mit LVGL | [solum-epaper-20-lvgl.yaml](examples/ESPHome20/solum-epaper-20-lvgl.yaml) | | |

Zum Home-Assistant-Beispiel gehört das optionale Paket [ha-aenderung.yaml](examples/ESPHome20/ha-aenderung.yaml): Es zeichnet zusätzlich neu, sobald sich ein angezeigter Wert spürbar ändert. Die Beispiele brauchen eine `secrets.yaml` mit `wifi_ssid` und `wifi_password`.

## Inhalt

| Ordner | Inhalt |
|---|---|
| [src/](src/) | Bibliothek: `SolumCommon.h` (Farben, Pins), `Epd20`, `Epd29`, `Epd35` |
| [examples/Demo20/](examples/Demo20/) | Demo 2,0" |
| [examples/Demo29/](examples/Demo29/) | Demo 2,9" |
| [examples/Demo35/](examples/Demo35/) | Demo 3,5" |
| [components/solum_epaper/](components/solum_epaper/) | ESPHome-Komponente |
| [examples/ESPHome20/](examples/ESPHome20/), [ESPHome29/](examples/ESPHome29/), [ESPHome35/](examples/ESPHome35/) | ESPHome-Beispiele |
| [extras/trace/](extras/trace/) | Signalvergleich Arduino-Treiber gegen ESPHome-Komponente, läuft auf dem Rechner |
| [extras/diagnose/](extras/diagnose/) | Diagnosefirmware: Panel erkennen, Testbilder, Reinigen; fertige `.bin` in `bin/` |
| [doc/](doc/) | Panel, Boards, Diagnose-Anleitung |

## Verwandt

- [ses-imagotag-bwr-epaper](https://github.com/DocBigs-Lab/ses-imagotag-bwr-epaper): Bibliothek `SesEpaper` für die Panels aus SES-imagotag-Preisschildern (7,4", 5,65", 4,2"), gleiche Boards

## Lizenz

MIT, siehe [LICENSE](LICENSE). Die Befehlsfolge des 2,0"- und 3,5"-Panels folgt dem Solum-Treiber in [OpenEPaperLink Tag_FW_nRF52811](https://github.com/OpenEPaperLink/Tag_FW_nRF52811) (`uc_variant_029.cpp`). Übernommen wurden nur Befehle und Werte, kein Code. Die Befehlsfolge des 2,9" ist mit der Diagnosefirmware am Panel ermittelt.
