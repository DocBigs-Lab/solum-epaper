// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
// Ablauf nach OpenEPaperLink Tag_FW_nRF52811, uc_variant_029.cpp (Solum-Controller 0x0D),
// wie in src/Epd20.cpp und src/Epd35.cpp.
#include "solum_epaper_bwry.h"

#include <cstring>

#include "esphome/core/log.h"

namespace esphome::solum_epaper {

static const char *const TAG = "solum_epaper";

// Farbcodes: 00 schwarz, 01 weiss, 10 gelb, 11 rot. MSB = erstes Pixel.
static uint8_t ink_code(Ink ink) {
  switch (ink) {
    case Ink::BLACK:
      return 0;
    case Ink::YELLOW:
      return 2;
    case Ink::RED:
      return 3;
    default:
      return 1;
  }
}

bool HOT SolumEpaperBwry::set_ink_(int x, int y, Ink ink) {
  uint32_t line, px;
  this->map_pixel_(x, y, line, px);
  const uint32_t i = line * this->line_bytes_ + (px >> 2);
  const uint8_t shift = (uint8_t) (6 - 2 * (px & 3));
  const uint8_t neu = (uint8_t) ((this->buf_[i] & ~(0x03 << shift)) | (ink_code(ink) << shift));
  if (neu == this->buf_[i])
    return false;
  this->buf_[i] = neu;
  return true;
}

void SolumEpaperBwry::fill_ink_(Ink ink) {
  const uint8_t c = ink_code(ink);
  memset(this->buf_, c << 6 | c << 4 | c << 2 | c, this->buffer_bytes_);
}

bool SolumEpaperBwry::init_panel_() {
  // Wie readChipId() im Arduino-Treiber: Reset, dann 0x70 lesen (24 Bit)
  this->mosi_pin_->pin_mode(gpio::FLAG_OUTPUT);
  this->clk_pin_->digital_write(false);
  this->hardware_reset_blocking_();
  this->bb_read_begin_(0x70);
  uint32_t id = 0;
  for (int i = 0; i < 3; i++)
    id = (id << 8) | this->bb_read_();
  this->bb_read_end_();
  this->chip_id_ = id;
  if (id != this->expected_chip_id_) {
    ESP_LOGE(TAG, "Chip-ID 0x%06" PRIX32 ", erwartet 0x%06" PRIX32 ": anderes Panel oder Verkabelung pruefen", id,
             this->expected_chip_id_);
    return false;
  }
  return true;
}

void SolumEpaperBwry::dump_panel_config_() {
  ESP_LOGCONFIG(TAG, "  Chip-ID: 0x%06" PRIX32 " (erwartet 0x%06" PRIX32 ")", this->chip_id_,
                this->expected_chip_id_);
}

void SolumEpaperBwry::build_refresh_ops_() {
  this->ops_.reserve(32);
  this->op_reset_();
  this->op_wait_busy_(2000, true);
  this->op_cmd_(0x4D, {0x55});              // herstellerspezifisch (Solum)
  this->op_cmd_(0xF3, {0x0A});              // herstellerspezifisch
  this->op_cmd_(0x31, {0x00});              // herstellerspezifisch
  this->op_cmd_(0x06, {0xE5, 0x35, 0x3C});  // Booster
  this->op_cmd_(0x50, {0x57});              // Rand/VCOM-Intervall
  this->op_cmd_(0x00, {0x07, 0x09, 0x00});  // Panel-Einstellung + Dummy-Byte wie bei Solum
  this->op_cmd_(0x10, this->buf_, this->buffer_bytes_);  // Bild, 2 Bit pro Pixel

  // Einschalten bis zum Start des Refresh am Stueck, Wartezeiten wie im Arduino-Treiber
  this->op_critical_(true);
  this->op_cmd_(0x04, nullptr, 0);  // Power ON
  this->op_wait_busy_(5000, true);
  this->op_cmd_(0x12, nullptr, 0);  // Refresh
  this->op_delay_ms_(5);
  this->op_critical_(false);
  this->op_mark_(MARK_REFRESH_START);
  this->op_wait_busy_(this->refresh_timeout_ms_, true);  // frueher Abbruch kostet Rot
  this->op_mark_(MARK_REFRESH_END);

  this->op_cmd_(0x02, nullptr, 0);  // Power OFF
  this->op_wait_busy_(5000, false);
}

// 152 Zeilen zu 200 Pixeln, Zeile 0 liegt unten (am Flexkabel), Pixel 0 links.
void SolumEpaper20::map_pixel_(int x, int y, uint32_t &line, uint32_t &px) const {
  line = (uint32_t) (this->height_ - 1 - y);
  px = (uint32_t) x;
}

// Zeile 0 liegt am Flexkabel (links), Pixel 0 oben; die ersten 8 Pixel sind verdeckt.
void SolumEpaper35::map_pixel_(int x, int y, uint32_t &line, uint32_t &px) const {
  line = (uint32_t) x;
  px = (uint32_t) y + 8;
}

}  // namespace esphome::solum_epaper
