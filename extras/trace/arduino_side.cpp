// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
#include <cstdio>
#include "common.h"
#include "Epd20.h"
#include "Epd29.h"
#include "Epd35.h"
template<typename E> static void draw(E &e, int w, int h) {
  for (auto &p : pattern(w, h))
    e.drawPixel(p.x, p.y, p.c == 1 ? EPD_BLACK : p.c == 2 ? EPD_RED : p.c == 3 ? EPD_YELLOW : EPD_WHITE);
}
// Start wie in den Demos: begin() liest die Kennung. Passt sie nicht, liefert
// begin() false und display() darf nichts senden.
template<typename E> static Run run(E &e, int w, int h, bool skip, const char *name) {
  Run r;
  sim::start_recording();
  if (skip) e.skipIdCheck();
  r.begin_ok = e.begin();
  r.setup = sim::take_events();
  draw(e, w, h);
  sim::start_recording();
  r.display_ok = e.display();
  r.refresh = sim::take_events();
  if (!r.begin_ok && !skip && !r.refresh.empty())
    fprintf(stderr, "Arduino %s: display() sendet trotz falscher Kennung\n", name);
  return r;
}
Run arduino_20(uint32_t chip, bool skip) {
  sim::reset(chip, 22000, 0x12, false);
  Epd20 e;
  Run r = run(e, 200, 152, skip, "20");
  r.chip = e.chipId();
  return r;
}
Run arduino_35(uint32_t chip, bool skip) {
  sim::reset(chip, 85000, 0x12, false);
  Epd35 e;
  Run r = run(e, 480, 224, skip, "35");
  r.chip = e.chipId();
  return r;
}
Run arduino_29(const uint8_t *user_id, bool skip) {
  sim::reset(0, 15000, 0x20, true, user_id);
  Epd29 e;
  Run r = run(e, 384, 168, skip, "29");
  r.chip = 0;
  return r;
}
