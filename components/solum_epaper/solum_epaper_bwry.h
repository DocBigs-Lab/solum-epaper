// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
// Vierfarb-Panels (Schwarz/Weiss/Gelb/Rot) aus Solum-Preisschildern mit dem
// Solum-Controller (Antwort auf 0x70: 48 01 01 bzw. 4C 06 02): 2 Bit pro Pixel
// in einer Ebene. Portierung von src/Epd20.* und src/Epd35.*, Ablauf unveraendert.
// Details: doc/panel-2.0-zoll.md, doc/panel-3.5-zoll.md
#pragma once

#include "solum_epaper.h"

namespace esphome::solum_epaper {

class SolumEpaperBwry : public SolumEpaperBase {
 public:
  // line_px: Pixel je Zeile im Panelformat (mit unsichtbarem Rand), lines: Zeilen
  SolumEpaperBwry(const char *name, int width, int height, uint32_t line_px, uint32_t lines,
                  uint32_t expected_chip_id, uint32_t refresh_timeout_ms)
      : SolumEpaperBase(name, width, height, line_px * lines / 4, 1, false),
        line_bytes_(line_px / 4),
        expected_chip_id_(expected_chip_id),
        refresh_timeout_ms_(refresh_timeout_ms) {}

 protected:
  bool set_ink_(int x, int y, Ink ink) override;
  void fill_ink_(Ink ink) override;
  bool init_panel_() override;
  void build_refresh_ops_() override;
  void dump_panel_config_() override;
  // Lage des Pixels (x, y) im Panelformat: Zeile und Pixel in der Zeile.
  virtual void map_pixel_(int x, int y, uint32_t &line, uint32_t &px) const = 0;

  const uint32_t line_bytes_;
  const uint32_t expected_chip_id_;
  const uint32_t refresh_timeout_ms_;
};

// 2,0" EL020L8C4C (Flexkabel FPC-8161), 200 x 152, Querformat mit Flexkabel unten.
class SolumEpaper20 : public SolumEpaperBwry {
 public:
  SolumEpaper20() : SolumEpaperBwry("Solum 2.0\" BWRY (EL020L8C4C)", 200, 152, 200, 152, 0x480101, 60000) {}

 protected:
  void map_pixel_(int x, int y, uint32_t &line, uint32_t &px) const override;
};

// 3,5" ELM35R8C4C (Flexkabel FPC-5300), 480 x 224, Querformat mit Flexkabel links.
// Im Panel 480 Zeilen zu 240 Pixeln, davon je 8 am Anfang und Ende unsichtbar.
class SolumEpaper35 : public SolumEpaperBwry {
 public:
  SolumEpaper35() : SolumEpaperBwry("Solum 3.5\" BWRY (ELM35R8C4C)", 480, 224, 240, 480, 0x4C0602, 180000) {}

 protected:
  void map_pixel_(int x, int y, uint32_t &line, uint32_t &px) const override;
};

}  // namespace esphome::solum_epaper
