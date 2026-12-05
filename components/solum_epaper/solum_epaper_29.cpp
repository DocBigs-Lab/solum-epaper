// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
// Befehlsfolge wie src/Epd29.cpp (mit der Diagnosefirmware am Panel ermittelt).
#include "solum_epaper_29.h"

#include <cstdio>
#include <cstring>

#include "esphome/core/log.h"

namespace esphome::solum_epaper {

static const char *const TAG = "solum_epaper";

// Panelformat: 384 Gate-Zeilen zu je 168 Source-Pixeln (21 Byte), 1 Bit pro Pixel
// und Ebene, MSB = erstes Pixel. Querformat mit Flexkabel links: Gate-Zeile 0
// liegt rechts, Source 0 oben.
// Ebene 0x24: 1 = weiss, Ebene 0x26: 1 = rot.
static constexpr uint16_t GATES = 384;
static constexpr uint16_t SOURCES = 168;
static constexpr uint8_t LINE_BYTES = SOURCES / 8;

bool HOT SolumEpaper29::set_ink_(int x, int y, Ink ink) {
  const uint32_t gate = (uint32_t) (GATES - 1 - x);
  const uint32_t source = (uint32_t) y;
  const uint32_t i = gate * LINE_BYTES + (source >> 3);
  const uint8_t m = (uint8_t) (0x80 >> (source & 7));
  const bool weiss = ink != Ink::BLACK && ink != Ink::RED;  // Gelb wird weiss
  const bool rot = ink == Ink::RED;
  const uint8_t bw = weiss ? (this->buf_[i] | m) : (this->buf_[i] & ~m);
  const uint8_t r = rot ? (this->buf2_[i] | m) : (this->buf2_[i] & ~m);
  if (bw == this->buf_[i] && r == this->buf2_[i])
    return false;
  this->buf_[i] = bw;
  this->buf2_[i] = r;
  return true;
}

void SolumEpaper29::fill_ink_(Ink ink) {
  const bool weiss = ink != Ink::BLACK && ink != Ink::RED;
  memset(this->buf_, weiss ? 0xFF : 0x00, this->buffer_bytes_);
  memset(this->buf2_, ink == Ink::RED ? 0xFF : 0x00, this->buffer_bytes_);
}

// Wie readUserId() im Arduino-Treiber: Software-Reset, dann 0x2E lesen (10 Byte).
// Die User-ID ist keine Typkennung des Herstellers, aber die einzige Kennung des
// Panels. Beim EL029D3WRA steht darin "PTY" (50 54 59), wie im Arduino-Treiber
// geprueft (Epd29::userIdOk).
bool SolumEpaper29::init_panel_() {
  this->hardware_reset_blocking_();
  const bool ok1 = this->wait_busy_blocking_(1000);
  this->send_blocking_(0x12);  // Software-Reset
  const bool ok2 = this->wait_busy_blocking_(2000);
  if (!ok1 || !ok2)
    ESP_LOGW(TAG, "BUSY bleibt nach dem Reset aktiv: Verkabelung pruefen");

  this->mosi_pin_->pin_mode(gpio::FLAG_OUTPUT);
  this->clk_pin_->digital_write(false);
  this->bb_read_begin_(0x2E);
  bool alle_ff = true, alle_00 = true;
  for (uint8_t &b : this->user_id_) {
    b = this->bb_read_();
    alle_ff = alle_ff && b == 0xFF;
    alle_00 = alle_00 && b == 0x00;
  }
  this->bb_read_end_();
  if (alle_ff || alle_00) {
    ESP_LOGE(TAG, "Keine Antwort auf 0x2E (User-ID): anderes Panel oder Verkabelung pruefen");
    return false;
  }
  for (int i = 0; i + 2 < 10; i++)
    if (this->user_id_[i] == 0x50 && this->user_id_[i + 1] == 0x54 && this->user_id_[i + 2] == 0x59)
      return true;
  ESP_LOGE(TAG, "User-ID ohne \"PTY\": kein EL029D3WRA, anderes Panel oder Verkabelung pruefen");
  return false;
}

void SolumEpaper29::dump_panel_config_() {
  char hex[10 * 3 + 1];
  for (int i = 0; i < 10; i++)
    snprintf(hex + i * 3, 4, "%02X ", this->user_id_[i]);
  hex[sizeof(hex) - 2] = '\0';
  ESP_LOGCONFIG(TAG, "  User-ID (0x2E): %s", hex);
}

void SolumEpaper29::build_refresh_ops_() {
  this->ops_.reserve(32);
  this->op_reset_();
  this->op_wait_busy_(1000, true);
  this->op_cmd_(0x12, nullptr, 0);  // Software-Reset
  this->op_wait_busy_(2000, true);

  this->op_cmd_(0x01, {(GATES - 1) & 0xFF, (GATES - 1) >> 8, 0x00});  // Gate-Zeilen
  this->op_cmd_(0x11, {0x03});                                        // x und y aufsteigend
  this->op_cmd_(0x44, {0x00, LINE_BYTES - 1});                        // RAM-Fenster Source (Byte)
  this->op_cmd_(0x45, {0x00, 0x00, (GATES - 1) & 0xFF, (GATES - 1) >> 8});  // RAM-Fenster Gate
  this->op_cmd_(0x3C, {0x05});                                        // Rand weiss
  this->op_cmd_(0x18, {0x80});                                        // interner Temperatursensor

  this->op_cmd_(0x4E, {0x00});
  this->op_cmd_(0x4F, {0x00, 0x00});
  this->op_cmd_(0x24, this->buf_, this->buffer_bytes_);  // schwarz/weiss
  this->op_cmd_(0x4E, {0x00});
  this->op_cmd_(0x4F, {0x00, 0x00});
  this->op_cmd_(0x26, this->buf2_, this->buffer_bytes_);  // rot

  // Ab hier fuehrt ein Neustart den Bildaufbau zu Ende
  this->op_critical_(true);
  this->op_cmd_(0x22, {0xF7});  // Temperatur + LUT aus OTP, Anzeige, danach Analogteil aus
  this->op_cmd_(0x20, nullptr, 0);
  this->op_critical_(false);
  this->op_mark_(MARK_REFRESH_START);
  this->op_wait_busy_(60000, true);  // ca. 15 s
  this->op_mark_(MARK_REFRESH_END);

  this->op_cmd_(0x10, {0x01});  // Deep Sleep
}

}  // namespace esphome::solum_epaper
