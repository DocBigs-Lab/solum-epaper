// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
// 2,9" BWR aus Solum-Preisschildern (EL029D3WRA, Panel HINK-E029A07-A1),
// Controller der SSD16xx-Familie, 384 x 168, Querformat mit Flexkabel links
// (wie im Preisschild).
// Zwei Bildebenen (Schwarz/Weiss und Rot), Ansteuerkurven im Controller.
// Portierung von src/Epd29.*, Ablauf unveraendert. Details: doc/panel-2.9-zoll.md
#pragma once

#include "solum_epaper.h"

namespace esphome::solum_epaper {

class SolumEpaper29 : public SolumEpaperBase {
 public:
  SolumEpaper29() : SolumEpaperBase("Solum 2.9\" BWR (EL029D3WRA)", 384, 168, 384 * 168 / 8, 2, true) {}

 protected:
  bool set_ink_(int x, int y, Ink ink) override;
  void fill_ink_(Ink ink) override;
  bool init_panel_() override;
  void build_refresh_ops_() override;
  void dump_panel_config_() override;

  uint8_t user_id_[10]{};
};

}  // namespace esphome::solum_epaper
