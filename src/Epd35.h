// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
// Treiber fuer das 3,5" Vierfarb-Panel (Schwarz/Weiss/Gelb/Rot) aus Solum-
// Preisschildern (ELM35R8C4C, Flexkabel FPC-5300), 480 x 224 Pixel sichtbar.
// Gleiche Befehlsfolge wie Epd20. Details: doc/panel-3.5-zoll.md
#pragma once

#include <Adafruit_GFX.h>
#include <Arduino.h>
#include <SPI.h>

#include "SolumCommon.h"

class Epd35 : public Adafruit_GFX {
public:
    static constexpr int16_t  WIDTH_PX  = 480;   // Querformat, Flexkabel links
    static constexpr int16_t  HEIGHT_PX = 224;
    static constexpr uint32_t BUFFER_BYTES = 480UL * 240 / 4;   // 2 Bit pro Pixel, mit unsichtbarem Rand: 28800

    explicit Epd35(const EpdPins &pins = EpdPins());
    ~Epd35();

    static constexpr uint32_t CHIP_ID = 0x4C0602;   // Antwort auf 0x70

    // Speicher anlegen, Pins und SPI einrichten, Chip-ID lesen. false, wenn kein
    // Speicher frei ist oder die Chip-ID nicht passt (idOk() unterscheidet).
    // Ohne passende Chip-ID sendet display() nichts: Die Hochspannung bleibt aus.
    bool begin();

    // Notausgang fuer unbekannte Varianten, auf eigenes Risiko: Chip-ID nicht
    // pruefen. Vor begin() aufrufen.
    void skipIdCheck(bool skip = true) { _skipIdCheck = skip; }

    // true, wenn begin() die passende Chip-ID gelesen hat (oder die Pruefung aus ist).
    bool idOk() const { return _idOk; }

    // In begin() gelesene Chip-ID.
    uint32_t chipId() const { return _chipId; }

    // Antwort auf Befehl 0x70 (24 Bit) neu lesen. Erwartet: CHIP_ID.
    uint32_t readChipId();

    // Puffer an das Panel senden und Refresh ausfuehren (ca. 85 s). false bei
    // BUSY-Timeout oder ohne erfolgreiches begin() (dann wird nichts gesendet).
    bool display();

    // Dauer des letzten Refresh in ms.
    uint32_t lastRefreshMs() const { return _lastRefreshMs; }

    // Adafruit_GFX
    void drawPixel(int16_t x, int16_t y, uint16_t color) override;
    void fillScreen(uint16_t color) override;

private:
    void sendCommand(uint8_t index, const uint8_t *data, uint32_t len);
    void sendCommand(uint8_t index, std::initializer_list<uint8_t> data);
    bool waitWhileBusy(uint32_t timeoutMs);
    void hardwareReset();

    EpdPins _pins;
    SPIClass *_spi = &SPI;
    SPISettings _spiSettings{4000000, MSBFIRST, SPI_MODE0};
    uint8_t *_buf = nullptr;   // 2 Bit pro Pixel im Panelformat
    uint32_t _lastRefreshMs = 0;
    uint32_t _chipId = 0;
    bool _idOk = false;
    bool _skipIdCheck = false;
};
