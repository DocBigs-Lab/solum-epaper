// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
#pragma once
#include "Arduino.h"
struct SPISettings { SPISettings(uint32_t, int, int) {} };
class SPIClass {
 public:
  void begin(int, int, int, int) {}
  void end() {}
  void beginTransaction(const SPISettings &) {}
  void endTransaction() {}
  uint8_t transfer(uint8_t b) { sim::spi_byte(b); return 0; }
  void writeBytes(const uint8_t *d, uint32_t n) { for (uint32_t i = 0; i < n; i++) sim::spi_byte(d[i]); }
};
inline SPIClass SPI;
