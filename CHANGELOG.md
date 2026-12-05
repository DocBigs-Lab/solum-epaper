# Changelog

## 0.2.0 (2026-12-05)

### Neu
- **Hochspannung nur bei erkanntem Panel.** Bibliothek, ESPHome-Komponente und Diagnosefirmware schalten ein Panel nur ein, wenn seine Kennung passt: Chip-ID `0x480101` (2,0") bzw. `0x4C0602` (3,5"), beim 2,9" eine User-ID mit „PTY“. Vorher meldeten sie eine falsche Kennung nur und bauten das Bild trotzdem auf. Bibliothek: `begin()` liest die Kennung und liefert `false`, wenn sie nicht passt; `display()` sendet dann nichts. Neu: `chipId()` bzw. `userId()`, `idOk()`, `skipIdCheck()` (Notausgang für unbekannte Varianten, vor `begin()`), `CHIP_ID`, `Epd29::userIdOk()`. Die Demos hören bei falscher Kennung auf. ESPHome: Die Komponente wird bei falscher Kennung gesperrt (`mark_failed`), neue Option `skip_id_check`. Diagnosefirmware: Testbilder nur bei passender Kennung, `u` schaltet die Prüfung ab. `extras/trace` prüft, dass bei falscher Kennung kein Byte an das Panel geht, und dass der Notausgang wirkt.
- `Epd29` für das Solum 2,9" BWR (EL029D3WRA, Panel HINK-E029A07-A1, 384 × 168, SSD16xx), Demo29. Querformat mit Flexkabel links wie im Preisschild (anfangs um 180° gedreht, mit einem Panel mit Werksbild korrigiert).
- `Epd35` für das Solum 3,5" BWRY (ELM35R8C4C, 480 × 224), Demo35.
- Diagnosefirmware erkennt das 2,9" und das 3,5".
- Demos zeigen die Adresse des Repos mit QR-Code.
- ESPHome-Komponente `solum_epaper` ([components/solum_epaper/](components/solum_epaper/)) mit `model: 2.0in`, `2.9in` und `3.5in`. Refresh nicht blockierend, vier Farben (jede Farbe wird zur nächsten Panelfarbe), LVGL-tauglich. Ein Neustart (OTA-Update, Neustart aus Home Assistant, Deep Sleep) bricht einen laufenden Refresh nicht ab.
- ESPHome-Beispiele: Demo für alle drei Panels, Home-Assistant- und LVGL-Beispiel für das 2,0" ([examples/ESPHome20/](examples/ESPHome20/), [ESPHome29/](examples/ESPHome29/), [ESPHome35/](examples/ESPHome35/)).
- Signalvergleich Arduino-Treiber gegen ESPHome-Komponente an einem nachgebildeten Panel ([extras/trace/](extras/trace/)).
- README: Hinweis, den Strom nicht während des Bildaufbaus zu trennen.

### Getestet
- Waveshare e-Paper ESP32 Driver Board mit allen drei Panels (Arduino-Demos und ESPHome): 2,0" Refresh 22,3 s, 2,9" 14,5–19,1 s, 3,5" 85,3 s.
- Seengreat ESP32-C6 E-Paper Driver Board mit allen drei Panels auch unter ESPHome (ESP-IDF): 2,0" 22,3 s, 2,9" 14,6 s, 3,5" 85,1 s.

## 0.1.0 (2026-11-21)

- `Epd20` für das Solum 2,0" BWRY (EL020L8C4C, 200 × 152), Demo20, Diagnosefirmware.
