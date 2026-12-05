// Demo: Epd29-Treiber mit Adafruit GFX auf dem Solum 2,9" BWR (384 x 168).
// Das Bild wird einmal beim Start gezeichnet.
// Board: Waveshare e-Paper ESP32 Driver Board (Schalter 1 = B, 2 = ON) oder,
// mit -DBOARD_SEENGREAT_C6, Seengreat ESP32-C6 E-Paper Driver Board (S1 = ON, S2 = ON).
//
// Serieller Monitor (115200 Baud):
//   d = Demo neu zeichnen
//   c = Panel reinigen: 2 Runden schwarz, rot, weiss (ca. 90 Sekunden)
#include <Arduino.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>

#include <Epd29.h>

#include "logo.h"
#include "qr.h"

#if defined(BOARD_SEENGREAT_C6)
static Epd29 epd(epdPinsSeengreatC6());
#else
static Epd29 epd;
#endif

// DocBigsLab-Logo: Haus-Icon rot, Schriftzug schwarz
static void drawLogo(int16_t x0, int16_t y0) {
    epd.drawBitmap(x0 + LOGO_ICON_X, y0 + LOGO_ICON_Y, LOGO_ICON_BITS, LOGO_ICON_W, LOGO_ICON_H, EPD_RED);
    epd.drawBitmap(x0 + LOGO_TEXT_X, y0 + LOGO_TEXT_Y, LOGO_TEXT_BITS, LOGO_TEXT_W, LOGO_TEXT_H, EPD_BLACK);
}

// QR-Code aus qr.h, jedes Modul als scale x scale Quadrat
static void drawQr(int16_t x0, int16_t y0, int16_t scale) {
    for (int16_t r = 0; r < QR_MODULES; r++) {
        for (int16_t c = 0; c < QR_MODULES; c++) {
            uint8_t b = pgm_read_byte(&QR_BITS[r * QR_BYTES_PER_ROW + c / 8]);
            if (b & (0x80 >> (c & 7))) epd.fillRect(x0 + c * scale, y0 + r * scale, scale, scale, EPD_BLACK);
        }
    }
}

static void drawDemo() {
    const int16_t W = epd.width(), H = epd.height();
    epd.fillScreen(EPD_WHITE);

    // Kopfzeile mit Link zum Repo
    epd.fillRect(0, 0, W, 30, EPD_RED);
    epd.setFont(&FreeSans9pt7b);
    epd.setTextColor(EPD_WHITE);
    epd.setCursor(10, 21);
    epd.print("github.com/DocBigs-Lab/solum-epaper");

    // Logo
    drawLogo(10, 42);

    // Farbfelder
    const uint16_t colors[3] = {EPD_BLACK, EPD_WHITE, EPD_RED};
    for (int i = 0; i < 3; i++) {
        int16_t x = 214 + i * 56;
        epd.fillRect(x, 42, 48, 47, colors[i]);
        epd.drawRect(x, 42, 48, 47, EPD_BLACK);
    }

    // Formen
    epd.fillCircle(36, 131, 26, EPD_BLACK);
    epd.fillCircle(36, 131, 13, EPD_RED);
    epd.fillTriangle(74, 157, 104, 105, 134, 157, EPD_RED);
    epd.drawTriangle(74, 157, 104, 105, 134, 157, EPD_BLACK);
    epd.fillRoundRect(148, 104, 146, 54, 9, EPD_BLACK);
    epd.setFont(&FreeSansBold12pt7b);
    epd.setTextColor(EPD_WHITE);
    epd.setCursor(162, 129);
    epd.print("Epd29");
    epd.setFont(&FreeSansBold9pt7b);
    epd.setTextColor(EPD_RED);
    epd.setCursor(162, 150);
    epd.print("2,9\" BWR");

    // QR-Code zum Repo, 2 px pro Modul, rundherum weiss
    drawQr(308, 95, 2);

    // Rahmen
    epd.drawRect(0, 0, W, H, EPD_BLACK);
}

static void refresh(const char *what) {
    Serial.printf("%s ...\n", what);
    bool ok = epd.display();
    Serial.printf("%s %s, Refresh %lu ms\n", what, ok ? "fertig" : "BUSY-Timeout",
                  (unsigned long)epd.lastRefreshMs());
}

static void clean() {
    const uint16_t seq[3] = {EPD_BLACK, EPD_RED, EPD_WHITE};
    for (int round = 0; round < 2; round++) {
        for (uint16_t c : seq) {
            epd.fillScreen(c);
            refresh("Reinigen");
        }
    }
}

static bool g_bereit = false;   // begin() ok: Panel erkannt

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n=== Demo Epd29 (Solum 2,9\" BWR) ===");
    // epd.skipIdCheck();   // Notausgang fuer unbekannte Varianten, auf eigenes Risiko
    bool ok = epd.begin();
    Serial.print("User-ID 0x2E:");
    for (int i = 0; i < 10; i++) Serial.printf(" %02X", epd.userId()[i]);
    Serial.println("  (EL029D3WRA: enthaelt 50 54 59 = \"PTY\")");
    if (!ok) {
        Serial.println(epd.idOk() ? "Kein Speicher frei."
                                  : "Panel passt nicht zu Epd29: kein Bildaufbau, Hochspannung bleibt aus.");
        return;
    }
    g_bereit = true;
    drawDemo();
    refresh("Demo");
    Serial.println("d = Demo neu zeichnen, c = reinigen");
}

void loop() {
    if (!g_bereit || !Serial.available()) return;
    switch (Serial.read()) {
        case 'd': drawDemo(); refresh("Demo"); break;
        case 'c': clean(); drawDemo(); refresh("Demo"); break;
        default: break;
    }
}
