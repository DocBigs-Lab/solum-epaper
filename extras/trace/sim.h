// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
// Nachgebildetes Panel: dekodiert Bytes (Bit-Bang oder Hardware-SPI), zeichnet
// CS-Rahmen und RST mit Zeit auf, beantwortet 0x70 (Chip-ID) und 0x2E (User-ID),
// haelt BUSY waehrend des Refresh aktiv.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace sim {

enum : int { CLK = 13, DIN = 14, CS = 15, DC = 27, RST = 26, BUSY = 25 };

struct Event {
  uint64_t t0_ns, t1_ns;  // Beginn/Ende (Rahmen) bzw. Zeitpunkt (RST)
  std::string text;       // kanonische Beschreibung ohne Zeit
};

// refresh_cmd: Befehl, nach dem BUSY fuer refresh_ms aktiv ist (Solum-Controller
// 0x12, SSD16xx 0x20). busy_active_high: SSD16xx meldet "beschaeftigt" mit HIGH,
// der Solum-Controller mit LOW. user_id10: Antwort auf 0x2E (oder nullptr).
void reset(uint32_t chip_id, uint32_t refresh_ms, uint8_t refresh_cmd, bool busy_active_high,
           const uint8_t *user_id10 = nullptr);
void pin_mode(int pin, bool input);
void write(int pin, bool level);
bool read(int pin);
void spi_byte(uint8_t b);  // Hardware-SPI (Arduino)
void advance_ns(uint64_t ns);
uint64_t now_ns();
void start_recording();
std::vector<Event> take_events();
extern uint64_t write_cost_ns;  // Zeit je GPIO-Schreibzugriff

}  // namespace sim
