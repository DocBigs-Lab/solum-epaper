// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include "../sim.h"
#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define MSBFIRST 1
#define SPI_MODE0 0
inline void pinMode(int p, int m) { sim::pin_mode(p, m != OUTPUT); }
inline void digitalWrite(int p, int v) { sim::write(p, v != 0); }
inline int digitalRead(int p) { return sim::read(p) ? HIGH : LOW; }
inline void delay(uint32_t ms) { sim::advance_ns((uint64_t) ms * 1000000ull); }
inline void delayMicroseconds(uint32_t us) { sim::advance_ns((uint64_t) us * 1000ull); }
inline uint32_t millis() { return (uint32_t) (sim::now_ns() / 1000000ull); }
