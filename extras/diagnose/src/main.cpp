/* =========================================================================
 * Diagnosefirmware fuer E-Paper-Panels aus Solum-Preisschildern
 *
 *   2,0" BWRY  EL020L8C4C, FPC-8161  Chip-ID 48 01 01  200 x 152, 2 Bit/Pixel
 *   3,5" BWRY  ELM35R8C4C, FPC-5300  Chip-ID 4C 06 02  Groesse noch offen
 *   2,9" BWR   EL029D3WRA, HINK-E029A07-A1  SSD16xx (Status 2F = 01,
 *              User-ID enthaelt "PTY"), 384 x 168
 *
 * Boards: Waveshare e-Paper ESP32 Driver Board (Umgebung esp32dev) und
 * Seengreat ESP32-C6 E-Paper Driver Board (Umgebung esp32c6).
 *
 * Eigenstaendig, nutzt die Bibliothek nicht. Bedienung ueber den seriellen
 * Monitor (115200 Baud), h zeigt das Menue. Unbekanntes Panel: zuerst nur
 * i, b und x senden, die lesen nur.
 * Anleitung: doc/diagnose.md, Panel: doc/panel-2.0-zoll.md
 * ========================================================================= */
#include <Arduino.h>

#if defined(BOARD_SEENGREAT_C6)
// Seengreat ESP32-C6 E-Paper Driver Board, S1 = ON (4-Draht), S2 = ON (0,47 Ohm)
#define PIN_SCK   5
#define PIN_DIN   4
#define PIN_CS    7
#define PIN_DC    3
#define PIN_RST   6
#define PIN_BUSY  2
#else
// Waveshare e-Paper ESP32 Driver Board, Schalter 1 = B, 2 = ON
#define PIN_SCK   13
#define PIN_DIN   14
#define PIN_CS    15
#define PIN_DC    27
#define PIN_RST   26
#define PIN_BUSY  25
#endif

// ---------- Bit-Bang SPI ----------------------------------------------------
static void bbByte(uint8_t v) {
    for (int i = 7; i >= 0; i--) {
        digitalWrite(PIN_SCK, LOW);
        digitalWrite(PIN_DIN, (v >> i) & 1);
        delayMicroseconds(1);
        digitalWrite(PIN_SCK, HIGH);
        delayMicroseconds(1);
    }
    digitalWrite(PIN_SCK, LOW);
}

static void sendIndex(uint8_t idx) {
    digitalWrite(PIN_DC, LOW);
    digitalWrite(PIN_CS, LOW);
    bbByte(idx);
    digitalWrite(PIN_CS, HIGH);
    digitalWrite(PIN_DC, HIGH);
}
static void sendIndexData(uint8_t idx, const uint8_t *d, int n) {
    sendIndex(idx);
    digitalWrite(PIN_CS, LOW);
    for (int i = 0; i < n; i++) bbByte(d[i]);
    digitalWrite(PIN_CS, HIGH);
}
static void sendIndex1(uint8_t idx, uint8_t v) { sendIndexData(idx, &v, 1); }

// BUSY low-aktiv: warten bis HIGH. Gibt Dauer aus, false bei Timeout.
static bool waitBusy(const char *what, uint32_t timeoutMs) {
    uint32_t t0 = millis();
    delay(1);
    while (digitalRead(PIN_BUSY) == LOW) {
        if (millis() - t0 > timeoutMs) {
            Serial.printf("  %s: TIMEOUT nach %lu ms (BUSY bleibt LOW)\n", what, (unsigned long)timeoutMs);
            return false;
        }
        delay(5);
    }
    Serial.printf("  %s: %lu ms\n", what, (unsigned long)(millis() - t0));
    return true;
}

static void hwReset(void) {
    digitalWrite(PIN_RST, HIGH); delay(5);
    digitalWrite(PIN_RST, LOW);  delay(10);
    digitalWrite(PIN_RST, HIGH); delay(10);
}

// ---------- Lesen ---------------------------------------------------------------
// Liest n Bytes nach cmd mit gegebenem Pull; zaehlt BUSY-LOW waehrend 50 ms danach
static void rdRaw(uint8_t cmd, uint8_t pull, uint8_t *buf, int n) {
    digitalWrite(PIN_CS, LOW);
    digitalWrite(PIN_DC, LOW); bbByte(cmd);
    digitalWrite(PIN_DC, HIGH);
    for (int i = 0; i < n; i++) {
        pinMode(PIN_DIN, pull); delayMicroseconds(2);
        uint8_t v = 0;
        for (int b = 7; b >= 0; b--) {
            digitalWrite(PIN_SCK, LOW);  delayMicroseconds(1);
            digitalWrite(PIN_SCK, HIGH); delayMicroseconds(1);
            v = (uint8_t)((v << 1) | digitalRead(PIN_DIN));
        }
        digitalWrite(PIN_SCK, LOW);
        buf[i] = v;
    }
    pinMode(PIN_DIN, OUTPUT);
    digitalWrite(PIN_CS, HIGH);
}

static void rd(uint8_t cmd, uint8_t pull, uint8_t *buf, int n, int *busyLow) {
    hwReset();
    rdRaw(cmd, pull, buf, n);
    int low = 0;
    for (int i = 0; i < 500; i++) { if (!digitalRead(PIN_BUSY)) low++; delayMicroseconds(100); }
    if (busyLow) *busyLow = low;
}

static bool isPanel20(const uint8_t *id) { return id[0] == 0x48 && id[1] == 0x01 && id[2] == 0x01; }
static bool isPanel35(const uint8_t *id) { return id[0] == 0x4C && id[1] == 0x06 && id[2] == 0x02; }
// Panels mit 0x70-ID: dort ist 0x12 der Refresh, SSD16xx-Befehle duerfen nicht hin
static bool isUcPanel(const uint8_t *id) { return isPanel20(id) || isPanel35(id); }

// Zeichnen nur, wenn das Panel erkannt ist (Chip-ID 2,0"/3,5" bzw. User-ID mit
// "PTY" beim 2,9"). Sonst bleibt die Hochspannung aus. Mit u fuer unbekannte
// Panels abschaltbar, auf eigenes Risiko.
static bool g_unbekannt = false;

static bool ucErkannt(void) {
    uint8_t id[3];
    rd(0x70, INPUT_PULLUP, id, 3, nullptr);
    if (isUcPanel(id)) return true;
    if (g_unbekannt) {
        Serial.printf("  0x70 = %02X %02X %02X unbekannt, Pruefung aus (u): zeichne trotzdem\n", id[0], id[1], id[2]);
        return true;
    }
    Serial.printf("  0x70 = %02X %02X %02X: kein 2,0\" oder 3,5\". Abbruch, Hochspannung bleibt aus.\n"
                  "  (u schaltet die Pruefung fuer unbekannte Panels ab, auf eigenes Risiko.)\n", id[0], id[1], id[2]);
    return false;
}

static void readId(void) {
    uint8_t b[3];
    rd(0x70, INPUT_PULLUP, b, 3, nullptr);
    const char *panel = isPanel20(b) ? "2,0\" BWRY EL020L8C4C (200 x 152)"
                      : isPanel35(b) ? "3,5\" BWRY ELM35R8C4C (Groesse offen, g waehlt)"
                                     : "unbekannt";
    Serial.printf("ID 0x70: %02X %02X %02X -> %s\n", b[0], b[1], b[2], panel);
    if (!isUcPanel(b)) Serial.println("  Kein 2,0\" BWRY. SSD16xx-Panel (z. B. 2,9\")? -> d");
    uint8_t t;
    rd(0x40, INPUT_PULLUP, &t, 1, nullptr);
    Serial.printf("Temperatur 0x40: %02X = %d Grad C\n", t, (int8_t)t);
}

static void busyDiag(void) {
    Serial.println("\n--- BUSY-Diagnose ---");
    hwReset();
    delay(200);   // Reset-Phase abwarten, sonst faellt die Pruefung in den BUSY-Wechsel
    pinMode(PIN_BUSY, INPUT_PULLUP);   delay(5); int up = digitalRead(PIN_BUSY);
    pinMode(PIN_BUSY, INPUT_PULLDOWN); delay(5); int dn = digitalRead(PIN_BUSY);
    Serial.printf("  Ruhe: Pull-up=%d Pull-down=%d -> %s\n", up, dn,
                  up == dn ? "getrieben" : "OFFEN (Pin nicht verbunden?)");
    digitalWrite(PIN_RST, LOW);  delay(10);
    digitalWrite(PIN_RST, HIGH);
    String s;
    for (int i = 0; i < 50; i++) { s += digitalRead(PIN_BUSY) ? '1' : '0'; delayMicroseconds(200); }
    s += '|';
    for (int i = 0; i < 200; i++) { s += digitalRead(PIN_BUSY) ? '1' : '0'; delayMicroseconds(500); }
    Serial.printf("  Verlauf (Pull-down, Reset 10 ms | danach 100 ms):\n  %s\n", s.c_str());
    pinMode(PIN_BUSY, INPUT);
}

// Nur Lese-/Abfragebefehle. Ausgelassen: Power ON, Refresh, Deep Sleep, OTP-Schreiben.
static void scanReads(void) {
    const uint8_t cmds[] = {0x40, 0x43, 0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77,
                            0x78, 0x79, 0x7A, 0x7B, 0x7C, 0x7D, 0x7E, 0x7F, 0x81, 0x82,
                            0x92, 0xB9, 0x1B, 0x2D, 0x2E, 0x2F, 0xF0, 0xF1};
    Serial.println("\n--- Lese-Scan (nur getriebene Antworten, 8 Byte) ---");
    uint8_t up[8], dn[8];
    for (uint8_t c : cmds) {
        int bl1, bl2;
        rd(c, INPUT_PULLUP, up, 8, &bl1);
        rd(c, INPUT_PULLDOWN, dn, 8, &bl2);
        int drv = 0;
        for (int i = 0; i < 8; i++) if (up[i] == dn[i]) drv++;
        if (drv == 0 && bl1 == 0) continue;
        Serial.printf("  %02X: ", c);
        for (int i = 0; i < 8; i++) {
            if (up[i] == dn[i]) Serial.printf("%02X ", up[i]); else Serial.print("-- ");
        }
        Serial.printf(" BUSY-low %d/500\n", bl1);
    }
    Serial.println("--- Scan fertig ---");
}

// ---------- Bilder ------------------------------------------------------------
// Panelformat 2,0": 152 Zeilen zu 200 Pixeln, 2 Bit pro Pixel, Zeile 0 unten am Flexkabel.
// Farbcodes: 00 schwarz, 01 weiss, 10 gelb, 11 rot.
// W = Pixel pro Datenzeile, H = Zeilen. Taste g schaltet zwischen den Kandidaten um,
// Taste k sendet zusaetzlich die Aufloesung mit 0x61.
struct Geo { int w, h; const char *name; };
static const Geo GEOS[] = {
    {200, 152, "2,0\" (bestaetigt)"},
    // 3,5": Lineal mit 384 x 184 zeigte 240 Pixel pro Panelzeile (kurze Seite),
    // Daten unten links, ca. 480 Zeilen
    {240, 480, "3,5\"? 240 x 480"},
    {224, 480, "3,5\"? 224 x 480"},
    {384, 184, "3,5\" 384 x 184 (erster Versuch, zu kurz)"},
};
static int g_geo = 0;
static bool g_tres = false;
static int W = 200, H = 152;
enum { C_BLACK = 0, C_WHITE = 1, C_YELLOW = 2, C_RED = 3 };
enum Pattern { P_BARS, P_RULER, P_EDGE, P_FILL };
static Pattern g_pattern = P_BARS;
static uint8_t g_fill = C_WHITE;

// x, y im Panelformat (y = 0 unten)
static uint8_t pixel(int x, int y) {
    switch (g_pattern) {
        case P_BARS:   // vier Balken, weisse Linie alle 50 Zeilen
            if (y % 50 == 0) return C_WHITE;
            return (uint8_t)(x * 4 / W == 0 ? C_BLACK : x * 4 / W == 1 ? C_WHITE : x * 4 / W == 2 ? C_YELLOW : C_RED);
        case P_RULER:  // schwarz alle 10 px, rot alle 50 px, gelbes Quadrat am Datenanfang (unten links)
            if (x < 24 && y < 24) return C_YELLOW;
            if (x % 50 == 0 || y % 50 == 0) return C_RED;
            if (x % 10 == 0 || y % 10 == 0) return C_BLACK;
            return C_WHITE;
        case P_EDGE:   // Raender: 8 px am Zeilenanfang/-ende rot, erste/letzte 8 Zeilen gelb,
                       // schwarze Linie direkt innerhalb, Mitte weiss mit Kreuz
            if (x < 8 || x >= W - 8) return C_RED;
            if (y < 8 || y >= H - 8) return C_YELLOW;
            if (x == 8 || x == W - 9 || y == 8 || y == H - 9) return C_BLACK;
            if (x == W / 2 || y == H / 2) return C_BLACK;
            return C_WHITE;
        default:
            return g_fill;
    }
}

static bool drawPanel(const char *name) {
    Serial.printf("\n--- %s (%d x %d, %d Byte) ---\n", name, W, H, W * H / 4);
    if (!ucErkannt()) return false;
    hwReset();
    if (!waitBusy("nach HW-Reset", 2000)) return false;
    sendIndex1(0x4D, 0x55);                       // herstellerspezifisch (Solum)
    sendIndex1(0xF3, 0x0A);
    sendIndex1(0x31, 0x00);
    const uint8_t bst[3] = {0xE5, 0x35, 0x3C};
    sendIndexData(0x06, bst, 3);                  // Booster
    sendIndex1(0x50, 0x57);                       // Rand/VCOM-Intervall
    const uint8_t psr[3] = {0x07, 0x09, 0x00};    // PSR + Dummy-Byte
    sendIndexData(0x00, psr, 3);
    if (g_tres) {
        const uint8_t tres[4] = {(uint8_t)(W >> 8), (uint8_t)W, (uint8_t)(H >> 8), (uint8_t)H};
        sendIndexData(0x61, tres, 4);             // Aufloesung
        Serial.printf("  0x61: %d x %d gesendet\n", W, H);
    }
    uint32_t t0 = millis();
    sendIndex(0x10);
    digitalWrite(PIN_CS, LOW);
    for (int y = 0; y < H; y++) {
        for (int xb = 0; xb < W / 4; xb++) {
            uint8_t v = 0;
            for (int k = 0; k < 4; k++) v = (uint8_t)((v << 2) | pixel(xb * 4 + k, y));
            bbByte(v);
        }
    }
    digitalWrite(PIN_CS, HIGH);
    Serial.printf("  Daten gesendet: %lu ms\n", (unsigned long)(millis() - t0));
    sendIndex(0x04);                              // Power ON
    bool pon = waitBusy("Power ON", 5000);
    sendIndex(0x12);                              // Refresh
    bool ok = waitBusy("Refresh", 180000);   // 3,5" braucht ca. 90 s
    sendIndex(0x02);                              // Power OFF
    waitBusy("Power OFF", 5000);
    Serial.println(pon && ok ? "Fertig." : "Ablauf nicht sauber (siehe Zeiten).");
    return pon && ok;
}

static void fill(uint8_t c, const char *name) {
    g_pattern = P_FILL;
    g_fill = c;
    drawPanel(name);
}

static void clean(void) {
    Serial.println("\n=== Reinigen: 2 Runden schwarz, rot, gelb, weiss ===");
    const uint8_t seq[4] = {C_BLACK, C_RED, C_YELLOW, C_WHITE};
    g_pattern = P_FILL;
    for (int r = 0; r < 2; r++) {
        for (uint8_t c : seq) {
            g_fill = c;
            if (!drawPanel("Reinigen")) return;
        }
    }
}

// ---------- SSD16xx (2,9" BWR, vermutet) -----------------------------------------
// Anderer Befehlssatz als das 2,0": BUSY ist HIGH-aktiv, Bild in zwei RAMs
// (0x24 schwarz/weiss, 1 = weiss; 0x26 rot, 1 = rot), Refresh mit 0x22/0x20.
// Geometrie: Lineal mit 128 x 296 zeigte am EL029D3WRA Rauschen ueber den 128
// Sources und ungesteuerte Gates nach 296; 168 x 384 am Panel bestaetigt.
static const int SW = 168;   // Source-Richtung (x, kurze Seite), 21 Byte pro Zeile
static const int SH = 384;   // Gate-Richtung (y, lange Seite), Zeilen

// BUSY high-aktiv: warten bis LOW
static bool waitBusyHigh(const char *what, uint32_t timeoutMs) {
    uint32_t t0 = millis();
    delay(1);
    while (digitalRead(PIN_BUSY) == HIGH) {
        if (millis() - t0 > timeoutMs) {
            Serial.printf("  %s: TIMEOUT nach %lu ms (BUSY bleibt HIGH)\n", what, (unsigned long)timeoutMs);
            return false;
        }
        delay(2);
    }
    Serial.printf("  %s: %lu ms\n", what, (unsigned long)(millis() - t0));
    return true;
}

static void printBytes(const char *label, const uint8_t *b, int n) {
    Serial.printf("  %s:", label);
    for (int i = 0; i < n; i++) Serial.printf(" %02X", b[i]);
    Serial.println();
}

// Erkennen: Software-Reset, Status, User-ID, OTP-Optionen, Temperatur.
// Steuert das Panel nicht an (kein Analogteil, kein Refresh). 0x12 ist beim
// 2,0" aber der Refresh-Befehl, deshalb vorher die 0x70-ID pruefen.
static void ssdDetect(void) {
    Serial.println("\n--- SSD16xx erkennen ---");
    uint8_t id[3];
    rd(0x70, INPUT_PULLUP, id, 3, nullptr);
    if (isUcPanel(id)) {
        Serial.printf("  0x70 = %02X %02X %02X: Panel mit 0x70-ID, kein SSD16xx. Abbruch.\n", id[0], id[1], id[2]);
        return;
    }
    hwReset();
    int afterReset = digitalRead(PIN_BUSY);
    waitBusyHigh("nach HW-Reset", 1000);
    sendIndex(0x12);                              // Software-Reset
    delay(1);
    int during = digitalRead(PIN_BUSY);
    bool swr = waitBusyHigh("SW-Reset 0x12", 2000);
    Serial.printf("  BUSY direkt nach HW-Reset=%d, waehrend SW-Reset=%d -> %s\n", afterReset, during,
                  swr && during == HIGH ? "passt zu SSD16xx (BUSY high-aktiv)"
                                        : "kein typisches SSD16xx-Verhalten");
    uint8_t b[11];
    rdRaw(0x2F, INPUT_PULLUP, b, 2);  printBytes("Status 0x2F (Pull-up)  ", b, 2);
    rdRaw(0x2F, INPUT_PULLDOWN, b, 2); printBytes("Status 0x2F (Pull-down)", b, 2);
    rdRaw(0x2E, INPUT_PULLUP, b, 10); printBytes("User-ID 0x2E", b, 10);
    rdRaw(0x2D, INPUT_PULLUP, b, 11); printBytes("OTP-Optionen 0x2D", b, 11);
    // Temperatur: interner Sensor, nur Takt + Temperatur laden (0xB1)
    sendIndex1(0x18, 0x80);
    sendIndex1(0x22, 0xB1);
    sendIndex(0x20);
    waitBusyHigh("Temperatur laden", 2000);
    uint8_t t[2], t2[2];
    rdRaw(0x1B, INPUT_PULLUP, t, 2);
    rdRaw(0x1B, INPUT_PULLDOWN, t2, 2);
    printBytes("Temperatur 0x1B (Pull-up)  ", t, 2);
    printBytes("Temperatur 0x1B (Pull-down)", t2, 2);
    if (t[0] == t2[0] && t[1] == t2[1]) {
        int16_t raw = (int16_t)((t[0] << 8) | t[1]) >> 4;   // 12 Bit, 1/16 Grad
        Serial.printf("  -> %.1f Grad C\n", raw / 16.0f);
    } else {
        Serial.println("  -> Leitung nicht getrieben, keine Antwort");
    }
    Serial.println("  Pull-up und Pull-down gleich = Controller treibt die Leitung.");
}

enum { S_BLACK, S_WHITE, S_RED };

// x in Source-Richtung, y in Gate-Richtung (y = 0 = Datenanfang)
static uint8_t pixel29(int x, int y) {
    switch (g_pattern) {
        case P_BARS:   // drei Balken entlang der langen Seite, weisse Linie alle 32 px
            if (x % 32 == 0) return S_WHITE;
            return (uint8_t)(y * 3 / SH == 0 ? S_BLACK : y * 3 / SH == 1 ? S_WHITE : S_RED);
        case P_RULER:  // schwarz alle 10 px, rot alle 50 px, rotes Quadrat am Datenanfang
            if (x < 24 && y < 24) return S_RED;
            if (x % 50 == 0 || y % 50 == 0) return S_RED;
            if (x % 10 == 0 || y % 10 == 0) return S_BLACK;
            return S_WHITE;
        default:
            return g_fill;
    }
}

static void ssdPlane(uint8_t cmd, bool red) {
    sendIndex1(0x4E, 0x00);                       // RAM-Adresse x
    const uint8_t ya[2] = {0x00, 0x00};
    sendIndexData(0x4F, ya, 2);                   // RAM-Adresse y
    sendIndex(cmd);
    digitalWrite(PIN_CS, LOW);
    for (int y = 0; y < SH; y++) {
        for (int xb = 0; xb < SW / 8; xb++) {
            uint8_t v = 0;
            for (int k = 0; k < 8; k++) {
                uint8_t c = pixel29(xb * 8 + k, y);
                bool bit = red ? (c == S_RED) : (c == S_WHITE);
                v = (uint8_t)((v << 1) | bit);
            }
            bbByte(v);
        }
    }
    digitalWrite(PIN_CS, HIGH);
}

static bool ssdDraw(const char *name) {
    Serial.printf("\n--- 2,9\" SSD16xx: %s ---\n", name);
    uint8_t id[3];
    rd(0x70, INPUT_PULLUP, id, 3, nullptr);
    if (isUcPanel(id)) {
        Serial.printf("  0x70 = %02X %02X %02X: Panel mit 0x70-ID, kein SSD16xx. Abbruch.\n", id[0], id[1], id[2]);
        return false;
    }
    hwReset();
    waitBusyHigh("nach HW-Reset", 1000);
    sendIndex(0x12);                              // Software-Reset
    if (!waitBusyHigh("SW-Reset", 2000)) return false;
    // User-ID lesen: beim EL029D3WRA steht darin "PTY" (50 54 59)
    uint8_t uid[10];
    rdRaw(0x2E, INPUT_PULLUP, uid, 10);
    bool pty = false;
    for (int i = 0; i + 2 < 10; i++)
        if (uid[i] == 0x50 && uid[i + 1] == 0x54 && uid[i + 2] == 0x59) pty = true;
    if (!pty) {
        printBytes("User-ID 0x2E", uid, 10);
        if (!g_unbekannt) {
            Serial.println("  Kein \"PTY\" in der User-ID: kein EL029D3WRA. Abbruch, Hochspannung bleibt aus.\n"
                           "  (u schaltet die Pruefung fuer unbekannte Panels ab, auf eigenes Risiko.)");
            return false;
        }
        Serial.println("  Kein \"PTY\", Pruefung aus (u): zeichne trotzdem");
    }
    const uint8_t drv[3] = {(uint8_t)((SH - 1) & 0xFF), (uint8_t)((SH - 1) >> 8), 0x00};
    sendIndexData(0x01, drv, 3);                  // Gate-Zeilen
    sendIndex1(0x11, 0x03);                       // x und y aufsteigend
    const uint8_t xw[2] = {0x00, (uint8_t)(SW / 8 - 1)};
    sendIndexData(0x44, xw, 2);                   // RAM-Fenster x (in Byte)
    const uint8_t yw[4] = {0x00, 0x00, (uint8_t)((SH - 1) & 0xFF), (uint8_t)((SH - 1) >> 8)};
    sendIndexData(0x45, yw, 4);                   // RAM-Fenster y
    sendIndex1(0x3C, 0x05);                       // Rand weiss
    sendIndex1(0x18, 0x80);                       // interner Temperatursensor
    uint32_t t0 = millis();
    ssdPlane(0x24, false);                        // schwarz/weiss
    ssdPlane(0x26, true);                         // rot
    Serial.printf("  Daten gesendet: %lu ms\n", (unsigned long)(millis() - t0));
    sendIndex1(0x22, 0xF7);                       // Temperatur + LUT aus OTP, Anzeige, Analog aus
    sendIndex(0x20);
    bool ok = waitBusyHigh("Refresh", 60000);
    sendIndex1(0x10, 0x01);                       // Deep Sleep
    Serial.println(ok ? "Fertig." : "Ablauf nicht sauber (siehe Zeiten).");
    return ok;
}

static void ssdFill(uint8_t c, const char *name) {
    g_pattern = P_FILL;
    g_fill = c;
    ssdDraw(name);
}

static void ssdClean(void) {
    Serial.println("\n=== 2,9\" reinigen: 2 Runden schwarz, rot, weiss ===");
    const uint8_t seq[3] = {S_BLACK, S_RED, S_WHITE};
    g_pattern = P_FILL;
    for (int r = 0; r < 2; r++) {
        for (uint8_t c : seq) {
            g_fill = c;
            if (!ssdDraw("Reinigen")) return;
        }
    }
}

static void menu(void) {
    Serial.println();
    Serial.println("--- Panel erkennen (nur lesend) ---");
    Serial.println("i = Chip-ID (0x70) und Temperatur (0x40), 48 01 01 = Solum 2,0\" BWRY");
    Serial.println("b = BUSY-Diagnose");
    Serial.println("x = Lesescan ausgewaehlter Befehle");
    Serial.printf("--- Panels mit 0x70-ID, 2 Bit/Pixel: jetzt %s, 0x61 %s ---\n",
                  GEOS[g_geo].name, g_tres ? "an" : "aus");
    Serial.println("g = naechste Groesse, k = Aufloesung mit 0x61 senden an/aus");
    Serial.println("t = Testbild: Balken schwarz, weiss, gelb, rot");
    Serial.println("l = Lineal: schwarz alle 10 px, rot alle 50 px, gelbes Quadrat unten links");
    Serial.println("e = Raender: 8 px rot (Zeilenanfang/-ende), 8 Zeilen gelb (Anfang/Ende)");
    Serial.println("w, s, r, y = ganze Flaeche weiss, schwarz, rot, gelb");
    Serial.println("c = Reinigen: 2 Runden schwarz, rot, gelb, weiss (ca. 3 Minuten)");
    Serial.println("--- 2,9\" BWR SSD16xx (168 x 384, Grossbuchstaben) ---");
    Serial.println("d = SSD16xx erkennen: SW-Reset, Status, User-ID, Temperatur");
    Serial.println("T = Testbild: Balken schwarz, weiss, rot");
    Serial.println("L = Lineal: schwarz alle 10 px, rot alle 50 px, rotes Quadrat am Datenanfang");
    Serial.println("W, S, R = ganze Flaeche weiss, schwarz, rot");
    Serial.println("C = Reinigen: 2 Runden schwarz, rot, weiss");
    Serial.printf("u = Zeichnen auch bei unbekanntem Panel (auf eigenes Risiko): jetzt %s\n",
                  g_unbekannt ? "AN" : "aus");
    Serial.println("h = dieses Menue");
}

void setup(void) {
    Serial.begin(115200);
    pinMode(PIN_CS, OUTPUT);   digitalWrite(PIN_CS, HIGH);
    pinMode(PIN_DC, OUTPUT);   digitalWrite(PIN_DC, HIGH);
    pinMode(PIN_RST, OUTPUT);  digitalWrite(PIN_RST, HIGH);
    pinMode(PIN_BUSY, INPUT);
    pinMode(PIN_DIN, OUTPUT);  digitalWrite(PIN_DIN, LOW);
    pinMode(PIN_SCK, OUTPUT);  digitalWrite(PIN_SCK, LOW);
    delay(1000);
    Serial.println("\n=== Diagnose Solum E-Paper ===");
    readId();
    menu();
}

void loop(void) {
    if (!Serial.available()) return;
    switch ((char)Serial.read()) {
        case 'i': readId(); break;
        case 'b': busyDiag(); break;
        case 'x': scanReads(); break;
        case 't': g_pattern = P_BARS;  drawPanel("Testbild: Balken"); menu(); break;
        case 'l': g_pattern = P_RULER; drawPanel("Lineal"); menu(); break;
        case 'e': g_pattern = P_EDGE;  drawPanel("Raender"); menu(); break;
        case 'w': fill(C_WHITE, "Flaeche weiss"); menu(); break;
        case 's': fill(C_BLACK, "Flaeche schwarz"); menu(); break;
        case 'r': fill(C_RED, "Flaeche rot"); menu(); break;
        case 'y': fill(C_YELLOW, "Flaeche gelb"); menu(); break;
        case 'c': clean(); menu(); break;
        case 'd': ssdDetect(); break;
        case 'T': g_pattern = P_BARS;  ssdDraw("Testbild: Balken"); menu(); break;
        case 'L': g_pattern = P_RULER; ssdDraw("Lineal"); menu(); break;
        case 'W': ssdFill(S_WHITE, "Flaeche weiss"); menu(); break;
        case 'S': ssdFill(S_BLACK, "Flaeche schwarz"); menu(); break;
        case 'R': ssdFill(S_RED, "Flaeche rot"); menu(); break;
        case 'C': ssdClean(); menu(); break;
        case 'g':
            g_geo = (g_geo + 1) % (int)(sizeof(GEOS) / sizeof(GEOS[0]));
            W = GEOS[g_geo].w; H = GEOS[g_geo].h;
            Serial.printf("Groesse: %s\n", GEOS[g_geo].name);
            break;
        case 'k': g_tres = !g_tres; Serial.printf("0x61: %s\n", g_tres ? "an" : "aus"); break;
        case 'u':
            g_unbekannt = !g_unbekannt;
            Serial.printf("Zeichnen bei unbekanntem Panel: %s\n", g_unbekannt ? "AN (auf eigenes Risiko)" : "aus");
            break;
        case 'h': case '?': menu(); break;
        default: break;
    }
}
