// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
// Befehlsfolge mit der Diagnosefirmware am Panel ermittelt (extras/diagnose, Taste L).
#include "Epd29.h"

// Panelformat: 384 Gate-Zeilen zu je 168 Source-Pixeln (21 Byte), 1 Bit pro Pixel
// und Ebene, MSB = erstes Pixel. Querformat mit Flexkabel links wie im
// Preisschild: Gate-Zeile 0 liegt rechts, Source 0 oben.
// Ebene 0x24: 1 = weiss, Ebene 0x26: 1 = rot.
static constexpr int16_t  GATES = Epd29::WIDTH_PX;    // lange Seite
static constexpr int16_t  SOURCES = Epd29::HEIGHT_PX; // kurze Seite
static constexpr uint32_t LINE_BYTES = SOURCES / 8;

Epd29::Epd29(const EpdPins &pins) : Adafruit_GFX(WIDTH_PX, HEIGHT_PX), _pins(pins) {}

Epd29::~Epd29() {
    free(_bw);
    free(_red);
}

bool Epd29::begin() {
    if (!_bw) _bw = (uint8_t *)malloc(PLANE_BYTES);
    if (!_red) _red = (uint8_t *)malloc(PLANE_BYTES);
    if (!_bw || !_red) return false;
    fillScreen(EPD_WHITE);

    pinMode(_pins.busy, INPUT);
    pinMode(_pins.rst, OUTPUT);
    digitalWrite(_pins.rst, HIGH);
    pinMode(_pins.dc, OUTPUT);
    digitalWrite(_pins.dc, HIGH);
    pinMode(_pins.cs, OUTPUT);
    digitalWrite(_pins.cs, HIGH);
    _spi->begin(_pins.sck, -1, _pins.din, -1);

    // Nur lesen, keine Hochspannung
    readUserId(_userId);
    _idOk = userIdOk(_userId) || _skipIdCheck;
    return _idOk;
}

bool Epd29::userIdOk(const uint8_t id[10]) {
    for (int i = 0; i + 2 < 10; i++)
        if (id[i] == 0x50 && id[i + 1] == 0x54 && id[i + 2] == 0x59) return true;
    return false;
}

// ---------- Zeichnen --------------------------------------------------------

void Epd29::drawPixel(int16_t x, int16_t y, uint16_t color) {
    if (x < 0 || y < 0 || x >= width() || y >= height()) return;
    int16_t t;
    switch (getRotation()) {
        case 1: t = x; x = WIDTH_PX - 1 - y; y = t; break;
        case 2: x = WIDTH_PX - 1 - x; y = HEIGHT_PX - 1 - y; break;
        case 3: t = x; x = y; y = HEIGHT_PX - 1 - t; break;
        default: break;
    }
    uint32_t gate = (uint32_t)(GATES - 1 - x);       // Gate-Zeile 0 liegt rechts
    uint32_t source = (uint32_t)y;                    // Source 0 liegt oben
    uint32_t i = gate * LINE_BYTES + (source >> 3);
    uint8_t mask = (uint8_t)(0x80 >> (source & 7));
    bool white = color != EPD_BLACK && color != EPD_RED;
    bool red = color == EPD_RED;
    _bw[i]  = white ? (_bw[i] | mask)  : (_bw[i] & ~mask);
    _red[i] = red   ? (_red[i] | mask) : (_red[i] & ~mask);
}

void Epd29::fillScreen(uint16_t color) {
    bool white = color != EPD_BLACK && color != EPD_RED;
    memset(_bw, white ? 0xFF : 0x00, PLANE_BYTES);
    memset(_red, color == EPD_RED ? 0xFF : 0x00, PLANE_BYTES);
}

// ---------- SPI ---------------------------------------------------------------

void Epd29::sendCommand(uint8_t index, const uint8_t *data, uint32_t len) {
    _spi->beginTransaction(_spiSettings);
    digitalWrite(_pins.dc, LOW);
    digitalWrite(_pins.cs, LOW);
    _spi->transfer(index);
    digitalWrite(_pins.cs, HIGH);
    digitalWrite(_pins.dc, HIGH);
    if (len) {
        digitalWrite(_pins.cs, LOW);
        _spi->writeBytes(data, len);
        digitalWrite(_pins.cs, HIGH);
    }
    _spi->endTransaction();
}

void Epd29::sendCommand(uint8_t index, std::initializer_list<uint8_t> data) {
    sendCommand(index, data.begin(), data.size());
}

bool Epd29::waitWhileBusy(uint32_t timeoutMs) {
    uint32_t t0 = millis();
    delay(1);
    while (digitalRead(_pins.busy) == HIGH) {   // HIGH = beschaeftigt (SSD16xx)
        if (millis() - t0 > timeoutMs) return false;
        delay(5);
    }
    return true;
}

void Epd29::hardwareReset() {
    digitalWrite(_pins.rst, HIGH); delay(5);
    digitalWrite(_pins.rst, LOW);  delay(10);
    digitalWrite(_pins.rst, HIGH); delay(10);
}

bool Epd29::softwareReset() {
    hardwareReset();
    bool ok = waitWhileBusy(1000);
    sendCommand(0x12, nullptr, 0);              // Software-Reset
    return waitWhileBusy(2000) && ok;
}

// Lesen ueber die bidirektionale Datenleitung geht nur per Bit-Bang.
void Epd29::readUserId(uint8_t id[10]) {
    softwareReset();
    _spi->end();
    pinMode(_pins.sck, OUTPUT);
    pinMode(_pins.din, OUTPUT);
    digitalWrite(_pins.sck, LOW);

    digitalWrite(_pins.cs, LOW);
    digitalWrite(_pins.dc, LOW);
    for (int b = 7; b >= 0; b--) {
        digitalWrite(_pins.sck, LOW);
        digitalWrite(_pins.din, (0x2E >> b) & 1);
        delayMicroseconds(1);
        digitalWrite(_pins.sck, HIGH);
        delayMicroseconds(1);
    }
    digitalWrite(_pins.sck, LOW);
    digitalWrite(_pins.dc, HIGH);
    pinMode(_pins.din, INPUT_PULLUP);
    delayMicroseconds(2);
    for (int n = 0; n < 10; n++) {
        uint8_t v = 0;
        for (int b = 0; b < 8; b++) {
            digitalWrite(_pins.sck, LOW);  delayMicroseconds(1);
            digitalWrite(_pins.sck, HIGH); delayMicroseconds(1);
            v = (uint8_t)((v << 1) | digitalRead(_pins.din));
        }
        id[n] = v;
    }
    digitalWrite(_pins.sck, LOW);
    digitalWrite(_pins.cs, HIGH);
    pinMode(_pins.din, OUTPUT);

    _spi->begin(_pins.sck, -1, _pins.din, -1);
}

// ---------- Bildaufbau ----------------------------------------------------------

bool Epd29::display() {
    if (!_idOk) return false;   // Panel nicht erkannt: nichts senden
    bool ok = softwareReset();
    sendCommand(0x01, {(GATES - 1) & 0xFF, (GATES - 1) >> 8, 0x00});   // Gate-Zeilen
    sendCommand(0x11, {0x03});                                         // x und y aufsteigend
    sendCommand(0x44, {0x00, LINE_BYTES - 1});                         // RAM-Fenster Source (Byte)
    sendCommand(0x45, {0x00, 0x00, (GATES - 1) & 0xFF, (GATES - 1) >> 8});   // RAM-Fenster Gate
    sendCommand(0x3C, {0x05});                                         // Rand weiss
    sendCommand(0x18, {0x80});                                         // interner Temperatursensor

    sendCommand(0x4E, {0x00});
    sendCommand(0x4F, {0x00, 0x00});
    sendCommand(0x24, _bw, PLANE_BYTES);                               // schwarz/weiss
    sendCommand(0x4E, {0x00});
    sendCommand(0x4F, {0x00, 0x00});
    sendCommand(0x26, _red, PLANE_BYTES);                              // rot

    sendCommand(0x22, {0xF7});      // Temperatur + LUT aus OTP, Anzeige, danach Analogteil aus
    sendCommand(0x20, nullptr, 0);
    uint32_t t0 = millis();
    ok = waitWhileBusy(60000) && ok;                                   // ca. 15 s
    _lastRefreshMs = millis() - t0;

    sendCommand(0x10, {0x01});                                         // Deep Sleep
    return ok;
}
