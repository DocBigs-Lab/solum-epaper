// Demo: Epd35-Treiber mit Adafruit GFX auf dem Solum 3,5" BWRY (480 x 224).
// Das Bild wird einmal beim Start gezeichnet. Ein Refresh dauert ca. 85 Sekunden.
// Board: Waveshare e-Paper ESP32 Driver Board (Schalter 1 = B, 2 = ON) oder,
// mit -DBOARD_SEENGREAT_C6, Seengreat ESP32-C6 E-Paper Driver Board (S1 = ON, S2 = ON).
//
// Serieller Monitor (115200 Baud):
//   d = Demo neu zeichnen
//   c = Panel reinigen: 2 Runden schwarz, rot, gelb, weiss (ca. 12 Minuten)
#include <Arduino.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>

#include <Epd35.h>

#include "logo.h"
#include "qr.h"

#if defined(BOARD_SEENGREAT_C6)
static Epd35 epd(epdPinsSeengreatC6());
#else
static Epd35 epd;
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

    // Kopfzeile
    epd.fillRect(0, 0, W, 34, EPD_RED);
    epd.setFont(&FreeSansBold12pt7b);
    epd.setTextColor(EPD_WHITE);
    epd.setCursor(12, 25);
    epd.print("Epd35");
    epd.setFont(&FreeSans9pt7b);
    epd.setCursor(112, 24);
    epd.print("github.com/DocBigs-Lab/solum-epaper");

    // Logo
    drawLogo(12, 50);

    // Farbfelder
    const uint16_t colors[4] = {EPD_BLACK, EPD_WHITE, EPD_YELLOW, EPD_RED};
    for (int i = 0; i < 4; i++) {
        int16_t x = 220 + i * 64;
        epd.fillRect(x, 50, 56, 47, colors[i]);
        epd.drawRect(x, 50, 56, 47, EPD_BLACK);
    }

    // Formen
    epd.fillCircle(48, 160, 38, EPD_BLACK);
    epd.fillCircle(48, 160, 20, EPD_YELLOW);
    epd.fillTriangle(104, 206, 144, 116, 184, 206, EPD_RED);
    epd.drawTriangle(104, 206, 144, 116, 184, 206, EPD_BLACK);
    epd.fillRoundRect(204, 116, 182, 90, 12, EPD_YELLOW);
    epd.drawRoundRect(204, 116, 182, 90, 12, EPD_BLACK);
    epd.setFont(&FreeSansBold12pt7b);
    epd.setTextColor(EPD_BLACK);
    epd.setCursor(222, 152);
    epd.print("Gelb kann");
    epd.setTextColor(EPD_RED);
    epd.setCursor(222, 186);
    epd.print("es auch!");

    // QR-Code zum Repo, 2 px pro Modul, rundherum weiss
    drawQr(400, 128, 2);

    // Rahmen
    epd.drawRect(0, 0, W, H, EPD_BLACK);
}

static void refresh(const char *what) {
    Serial.printf("%s ... (ca. 85 s)\n", what);
    bool ok = epd.display();
    Serial.printf("%s %s, Refresh %lu ms\n", what, ok ? "fertig" : "BUSY-Timeout",
                  (unsigned long)epd.lastRefreshMs());
}

static void clean() {
    const uint16_t seq[4] = {EPD_BLACK, EPD_RED, EPD_YELLOW, EPD_WHITE};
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
    Serial.println("\n=== Demo Epd35 (Solum 3,5\" BWRY) ===");
    // epd.skipIdCheck();   // Notausgang fuer unbekannte Varianten, auf eigenes Risiko
    bool ok = epd.begin();
    Serial.printf("Chip-ID 0x70: %06lX (erwartet 4C0602)\n", (unsigned long)epd.chipId());
    if (!ok) {
        Serial.println(epd.idOk() ? "Kein Speicher frei."
                                  : "Panel passt nicht zu Epd35: kein Bildaufbau, Hochspannung bleibt aus.");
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
