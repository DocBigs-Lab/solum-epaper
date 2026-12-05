// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
#include "sim.h"

#include <cstdio>
#include <deque>
#include <map>

namespace sim {

uint64_t write_cost_ns = 400;

static uint64_t t_ns = 0;
static std::map<int, bool> level, is_input;
static bool recording = false;
static std::vector<Event> events;

// Rahmen
static bool in_frame = false;
static uint64_t frame_t0 = 0;
static std::string frame_text;
static std::vector<uint8_t> frame_data;
static int frame_dc = -1;
static int read_bits = 0;

// Bit-Bang
static uint8_t shift = 0;
static int nbits = 0;
static std::deque<int> response;  // Antwortbits
static int out_bit = 1;

static uint32_t chip_id_;
static uint8_t user_id_[10];
static uint32_t refresh_ms_;
static uint64_t busy_until = 0;
static uint8_t refresh_cmd_ = 0x12;
static bool busy_active_high_ = false;

static uint32_t crc32(const std::vector<uint8_t> &d) {
  uint32_t c = 0xFFFFFFFF;
  for (uint8_t b : d) {
    c ^= b;
    for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320 & (0u - (c & 1)));
  }
  return ~c;
}

static void flush_data() {
  if (frame_data.empty()) return;
  char buf[64];
  std::string s = frame_dc ? "D" : "C";
  if (frame_data.size() <= 16) {
    for (uint8_t b : frame_data) {
      snprintf(buf, sizeof buf, " %02x", b);
      s += buf;
    }
  } else {
    snprintf(buf, sizeof buf, " n=%zu crc=%08x", frame_data.size(), crc32(frame_data));
    s += buf;
  }
  if (!frame_text.empty()) frame_text += " |";
  frame_text += " " + s;
  frame_data.clear();
}

static void push_response_byte(uint8_t b) {
  for (int i = 7; i >= 0; i--) response.push_back((b >> i) & 1);
}

static void on_byte(uint8_t b) {
  bool dc = level[DC];
  if ((int) dc != frame_dc) {
    flush_data();
    frame_dc = dc;
  }
  frame_data.push_back(b);
  if (!dc) {
    response.clear();
    if (b == 0x70) {
      push_response_byte(chip_id_ >> 16);
      push_response_byte(chip_id_ >> 8);
      push_response_byte(chip_id_);
    } else if (b == 0x2E) {
      for (uint8_t o : user_id_) push_response_byte(o);
    }
    if (b == refresh_cmd_) busy_until = t_ns + (uint64_t) refresh_ms_ * 1000000ull;
  }
}

void reset(uint32_t chip_id, uint32_t refresh_ms, uint8_t refresh_cmd, bool busy_active_high,
           const uint8_t *user_id10) {
  refresh_cmd_ = refresh_cmd;
  busy_active_high_ = busy_active_high;
  t_ns = 1000000000ull;
  level.clear();
  is_input.clear();
  level[CS] = 1;
  level[DC] = 1;
  level[RST] = 1;
  level[CLK] = 0;
  recording = false;
  events.clear();
  in_frame = false;
  response.clear();
  chip_id_ = chip_id;
  for (int i = 0; i < 10; i++) user_id_[i] = user_id10 ? user_id10[i] : 0xFF;
  refresh_ms_ = refresh_ms;
  busy_until = 0;
}

void pin_mode(int pin, bool input) { is_input[pin] = input; }

void write(int pin, bool lv) {
  t_ns += write_cost_ns;
  bool old = level[pin];
  level[pin] = lv;
  if (old == lv) return;
  if (pin == RST) {
    if (recording) events.push_back({t_ns, t_ns, std::string("RST ") + (lv ? "1" : "0")});
    if (!lv) busy_until = 0;
  } else if (pin == CS) {
    if (!lv) {
      in_frame = true;
      frame_t0 = t_ns;
      frame_text.clear();
      frame_data.clear();
      frame_dc = -1;
      nbits = 0;
      read_bits = 0;
    } else if (in_frame) {
      flush_data();
      if (nbits) frame_text += " BITS" + std::to_string(nbits);
      if (read_bits) frame_text += " READ" + std::to_string(read_bits / 8) + (read_bits % 8 ? "+" : "");
      if (frame_text.empty()) frame_text = " (leer)";
      if (recording) events.push_back({frame_t0, t_ns, "CS" + frame_text});
      in_frame = false;
    }
  } else if (pin == CLK && lv && in_frame) {
    if (is_input[DIN]) {
      out_bit = response.empty() ? 1 : response.front();
      if (!response.empty()) response.pop_front();
      read_bits++;
    } else {
      shift = (uint8_t) ((shift << 1) | (level[DIN] ? 1 : 0));
      if (++nbits == 8) {
        nbits = 0;
        on_byte(shift);
      }
    }
  }
}

bool read(int pin) {
  if (pin == BUSY) return (t_ns < busy_until) == busy_active_high_;
  if (pin == DIN) return out_bit;
  return level[pin];
}

void spi_byte(uint8_t b) {
  t_ns += 2000;  // 4 MHz
  if (in_frame) on_byte(b);
}

void advance_ns(uint64_t ns) { t_ns += ns; }
uint64_t now_ns() { return t_ns; }
void start_recording() {
  recording = true;
  events.clear();
}
std::vector<Event> take_events() {
  recording = false;
  return std::move(events);
}

}  // namespace sim
