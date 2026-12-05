// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
#pragma once
#include "Arduino.h"
class Adafruit_GFX {
 public:
  Adafruit_GFX(int16_t w, int16_t h) : w_(w), h_(h) {}
  virtual ~Adafruit_GFX() = default;
  virtual void drawPixel(int16_t x, int16_t y, uint16_t color) = 0;
  virtual void fillScreen(uint16_t color) {
    for (int y = 0; y < h_; y++) for (int x = 0; x < w_; x++) drawPixel(x, y, color);
  }
  int16_t width() const { return w_; }
  int16_t height() const { return h_; }
  uint8_t getRotation() const { return 0; }
 protected:
  int16_t w_, h_;
};
