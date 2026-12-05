// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
#pragma once
#include <cstdint>
#include <vector>
#include "sim.h"
struct Px { int x, y, c; };  // c: 0 weiss, 1 schwarz, 2 rot, 3 gelb
// Gleiches Muster fuer beide Treiber: Rahmen, Diagonale, rotes und gelbes Rechteck, Rauschen
inline std::vector<Px> pattern(int w, int h) {
  std::vector<Px> v;
  for (int x = 0; x < w; x++) { v.push_back({x, 0, 1}); v.push_back({x, h - 1, 1}); }
  for (int y = 0; y < h; y++) { v.push_back({0, y, 1}); v.push_back({w - 1, y, 1}); }
  for (int i = 0; i < h; i++) v.push_back({i * w / h, i, 1});
  for (int y = 20; y < 60; y++) for (int x = 30; x < 120; x++) v.push_back({x, y, 2});
  for (int y = 70; y < 110; y++) for (int x = 60; x < 150; x++) v.push_back({x, y, 3});
  uint32_t s = 12345;
  for (int i = 0; i < 5000; i++) {
    s = s * 1103515245u + 12345u;
    v.push_back({(int) ((s >> 8) % w), (int) ((s >> 16) % h), (int) ((s >> 4) % 4)});
  }
  return v;
}
struct Run {
  std::vector<sim::Event> setup, refresh;
  uint32_t chip = 0;
  bool begin_ok = true, display_ok = true;  // Arduino: Rueckgabe von begin()/display()
  bool failed = false;                      // ESPHome: Komponente gesperrt
};
// User-ID des 2,9" (Antwort auf 0x2E), aus doc/panel-2.9-zoll.md
inline const uint8_t USER_ID_29[10] = {0x00, 0x0C, 0x01, 0x22, 0x00, 0x50, 0x54, 0x59, 0x21, 0x0F};
// Antwortet, aber ohne "PTY": anderes SSD16xx-Panel
inline const uint8_t USER_ID_FREMD[10] = {0x00, 0x0C, 0x01, 0x22, 0x00, 0x41, 0x42, 0x43, 0x21, 0x0F};
// chip/user_id: Kennung, die das nachgebildete Panel liefert; skip: Pruefung abschalten
Run arduino_20(uint32_t chip = 0x480101, bool skip = false);
Run arduino_29(const uint8_t *user_id = USER_ID_29, bool skip = false);
Run arduino_35(uint32_t chip = 0x4C0602, bool skip = false);
// shutdown_after_ms > 0: Neustart (on_shutdown) nach so viel ms Bildaufbau
Run esphome_20(uint32_t loop_gap_ms, uint32_t shutdown_after_ms = 0, uint32_t chip = 0x480101, bool skip = false);
Run esphome_29(uint32_t loop_gap_ms, uint32_t shutdown_after_ms = 0, const uint8_t *user_id = USER_ID_29,
               bool skip = false);
Run esphome_35(uint32_t loop_gap_ms, uint32_t shutdown_after_ms = 0, uint32_t chip = 0x4C0602, bool skip = false);
