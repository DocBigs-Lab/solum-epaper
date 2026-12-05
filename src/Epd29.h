// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
// Treiber fuer das 2,9" Dreifarb-Panel (Schwarz/Weiss/Rot) aus Solum-
// Preisschildern (EL029D3WRA, Panel HINK-E029A07-A1), 384 x 168 Pixel,
// Controller aus der SSD16xx-Familie. Details: doc/panel-2.9-zoll.md
#pragma once

#include <Adafruit_GFX.h>
#include <Arduino.h>
#include <SPI.h>

#include "SolumCommon.h"

class Epd29 : public Adafruit_GFX {
public:
    static constexpr int16_t  WIDTH_PX  = 384;   // Querformat, Flexkabel links (wie im Preisschild)
    static constexpr int16_t  HEIGHT_PX = 168;
    static constexpr uint32_t PLANE_BYTES = (uint32_t)WIDTH_PX * HEIGHT_PX / 8;   // 8064 je Ebene

    explicit Epd29(const EpdPins &pins = EpdPins());
    ~Epd29();

    // Speicher anlegen, Pins und SPI einrichten, User-ID lesen. false, wenn kein
    // Speicher frei ist oder die User-ID kein "PTY" enthaelt (idOk() unterscheidet).
    // Ohne passende Kennung sendet display() nichts: Die Hochspannung bleibt aus.
    bool begin();

    // Notausgang fuer unbekannte Varianten, auf eigenes Risiko: User-ID nicht
    // pruefen. Vor begin() aufrufen.
    void skipIdCheck(bool skip = true) { _skipIdCheck = skip; }

    // true, wenn begin() eine User-ID mit "PTY" gelesen hat (oder die Pruefung aus ist).
    bool idOk() const { return _idOk; }

    // In begin() gelesene User-ID (10 Byte).
    const uint8_t *userId() const { return _userId; }

    // true, wenn die User-ID "PTY" (50 54 59) enthaelt wie beim EL029D3WRA.
    static bool userIdOk(const uint8_t id[10]);

    // User-ID des Controllers neu lesen (Befehl 0x2E, 10 Byte). Beim EL029D3WRA
    // steht darin "PTY" (50 54 59), wie auf dem Aufkleber am Panel. Sie ist keine
    // Typkennung des Herstellers, sondern die einzige Kennung, die das Panel liefert.
    void readUserId(uint8_t id[10]);

    // Puffer an das Panel senden und Refresh ausfuehren (ca. 15 s). false bei
    // BUSY-Timeout oder ohne erfolgreiches begin() (dann wird nichts gesendet).
    bool display();

    // Dauer des letzten Refresh in ms.
    uint32_t lastRefreshMs() const { return _lastRefreshMs; }

    // Adafruit_GFX. EPD_YELLOW gibt es auf diesem Panel nicht und wird weiss gezeichnet.
    void drawPixel(int16_t x, int16_t y, uint16_t color) override;
    void fillScreen(uint16_t color) override;

private:
    void sendCommand(uint8_t index, const uint8_t *data, uint32_t len);
    void sendCommand(uint8_t index, std::initializer_list<uint8_t> data);
    bool waitWhileBusy(uint32_t timeoutMs);
    void hardwareReset();
    bool softwareReset();

    EpdPins _pins;
    SPIClass *_spi = &SPI;
    SPISettings _spiSettings{4000000, MSBFIRST, SPI_MODE0};
    uint8_t *_bw  = nullptr;   // Ebene schwarz/weiss, 1 = weiss
    uint8_t *_red = nullptr;   // Ebene rot, 1 = rot
    uint32_t _lastRefreshMs = 0;
    uint8_t _userId[10] = {};
    bool _idOk = false;
    bool _skipIdCheck = false;
};
