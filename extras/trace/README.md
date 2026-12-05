# Signalvergleich Arduino ↔ ESPHome

Prüft auf dem Rechner, ohne Panel, ob die ESPHome-Komponente ([components/solum_epaper/](../../components/solum_epaper/)) dieselben Signale an das Panel schickt wie der Arduino-Treiber ([src/](../../src/)).

Beide laufen gegen ein nachgebildetes Panel ([sim.cpp](sim.cpp)). Es liest die Bytes direkt von den Pins: bei Bit-Bang von CLK/DIN, beim Arduino-Treiber aus dem Hardware-SPI. Es zeichnet jeden CS-Rahmen (Befehl, Daten, DC) und jeden Wechsel an RST mit Zeit auf und beantwortet die Lesebefehle `0x70` (Chip-ID) und `0x2E` (User-ID des 2,9"). Nach dem Refresh-Befehl (`0x12` beim 2,0" und 3,5", `0x20` beim 2,9") hält es BUSY so lange aktiv wie ein echter Refresh dauert. Beide Treiber zeichnen dasselbe Muster aus Rahmen, Diagonale, rotem und gelbem Rechteck und Rauschen.

ESPHome ruft `loop()` dabei wie auf dem Gerät nur in festen Abständen auf (Standard 16 ms).

Außerdem prüft der Vergleich falsche Kennungen (Chip-ID eines anderen Panels, User-ID ohne „PTY“): `begin()` muss `false` liefern, die ESPHome-Komponente muss gesperrt sein, und beim Bildaufbau darf kein einziges Byte an das Panel gehen. Mit `skipIdCheck()` bzw. `skip_id_check` muss der Bildaufbau trotzdem laufen.

## Aufruf

Braucht nur einen C++20-Compiler (clang oder gcc) und `make`.

```
cd extras/trace
make              # bauen und vergleichen, loop() alle 16 ms
make run GAP=1    # loop() jede Millisekunde
make dump         # zusätzlich alle Ereignisse beider Treiber ausgeben
```

- **Inhalt** vergleicht Befehle, Parameter, Bilddaten (Länge und CRC) und RST exakt. Bei einer Abweichung ist der Rückgabewert 1.
- **Pausen** vergleicht die Zeit zwischen zwei Ereignissen. Abweichungen über 1,5 ms werden aufgelistet, ändern den Rückgabewert aber nicht.

Zusätzlich prüft der Vergleich einen Neustart (`on_shutdown()`, z. B. bei einem OTA-Update): mitten im Refresh müssen die Signale trotzdem dem vollständigen Ablauf entsprechen; während noch Bilddaten gesendet werden, darf der Refresh nicht starten.

Stand 2026-12: Der Inhalt ist für alle drei Panels identisch, beim Start (Lesen der Kennung) und beim Bildaufbau. Unter ESPHome sind nur Pausen außerhalb des Einschaltens länger: nach dem Reset und nach dem Ende des Refresh um 50 bis 70 ms, weil ESPHome BUSY erst nach 50 ms ununterbrochen „frei“ als fertig wertet und `loop()` nur alle 16 ms läuft. Vom Einschalten bis zum Start des Refresh läuft ESPHome am Stück, mit denselben Wartezeiten wie der Arduino-Treiber.
