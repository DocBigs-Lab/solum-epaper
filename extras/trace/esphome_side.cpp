// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
#include <cstdio>
#include "common.h"
#include "solum_epaper_bwry.h"
#include "solum_epaper_29.h"
bool g_log = false;
using namespace esphome;
struct Pins {
  SimPin clk{sim::CLK, false}, din{sim::DIN, false}, cs{sim::CS, false}, dc{sim::DC, false}, rst{sim::RST, false},
      busy{sim::BUSY, true};
};
template<typename D>
static Run run(D &d, uint32_t loop_gap_ms, int w, int h, uint32_t shutdown_after_ms, bool skip) {
  Run r;
  static Pins p;
  d.set_clk_pin(&p.clk); d.set_mosi_pin(&p.din); d.set_cs_pin(&p.cs); d.set_dc_pin(&p.dc);
  d.set_reset_pin(&p.rst); d.set_busy_pin(&p.busy);
  d.set_skip_id_check(skip);
  sim::start_recording();
  d.setup();
  r.setup = sim::take_events();
  r.chip = d.chip_id();
  r.failed = d.is_failed();
  d.writer_ = [w, h](display::Display &it) {
    for (auto &px : pattern(w, h))
      it.draw_pixel_at(px.x, px.y,
                       px.c == 1   ? Color(0, 0, 0)
                       : px.c == 2 ? Color(255, 0, 0)
                       : px.c == 3 ? Color(255, 255, 0)
                                   : Color(255, 255, 255));
  };
  sim::start_recording();
  d.update();
  int guard = 0;
  uint32_t verstrichen = 0;
  while (d.is_refreshing() && guard++ < 1000000) {
    sim::advance_ns((uint64_t) loop_gap_ms * 1000000ull);
    verstrichen += loop_gap_ms;
    if (shutdown_after_ms && verstrichen >= shutdown_after_ms) {
      d.on_shutdown();  // Neustart: OTA-Update oder Neustart aus Home Assistant
      if (d.is_refreshing()) fprintf(stderr, "on_shutdown(): Bildaufbau laeuft noch\n");
      break;
    }
    d.loop();
  }
  r.refresh = sim::take_events();
  return r;
}
Run esphome_20(uint32_t gap, uint32_t shutdown_after_ms, uint32_t chip, bool skip) {
  sim::reset(chip, 22000, 0x12, false);
  auto *d = new solum_epaper::SolumEpaper20();
  return run(*d, gap, 200, 152, shutdown_after_ms, skip);
}
Run esphome_35(uint32_t gap, uint32_t shutdown_after_ms, uint32_t chip, bool skip) {
  sim::reset(chip, 85000, 0x12, false);
  auto *d = new solum_epaper::SolumEpaper35();
  return run(*d, gap, 480, 224, shutdown_after_ms, skip);
}
Run esphome_29(uint32_t gap, uint32_t shutdown_after_ms, const uint8_t *user_id, bool skip) {
  sim::reset(0, 15000, 0x20, true, user_id);
  auto *d = new solum_epaper::SolumEpaper29();
  return run(*d, gap, 384, 168, shutdown_after_ms, skip);
}
