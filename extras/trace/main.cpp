// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
// Vergleich der Pin-Signale Arduino-Treiber gegen ESPHome-Komponente, siehe README.md
#include "common.h"

static void dump(const char *title, const std::vector<sim::Event> &ev) {
  printf("--- %s (%zu Ereignisse)\n", title, ev.size());
  uint64_t prev = ev.empty() ? 0 : ev[0].t0_ns;
  for (auto &e : ev) {
    printf("  %+9.3f ms  %s\n", (e.t0_ns - prev) / 1e6, e.text.c_str());
    prev = e.t1_ns;
  }
}

// Vergleicht Inhalt exakt und die Pausen zwischen den Ereignissen.
static bool compare(const char *name, const std::vector<sim::Event> &a, const std::vector<sim::Event> &b,
                    double tol_ms) {
  printf("\n=== %s: Arduino %zu / ESPHome %zu Ereignisse\n", name, a.size(), b.size());
  size_t n = std::min(a.size(), b.size());
  size_t first = n;
  for (size_t i = 0; i < n; i++)
    if (a[i].text != b[i].text) { first = i; break; }
  bool same = first == n && a.size() == b.size();
  if (same) {
    printf("Inhalt: IDENTISCH (alle Befehle, Daten, CRC der Bildebenen, RST)\n");
  } else {
    printf("Inhalt: ABWEICHUNG ab Ereignis %zu\n", first);
    for (size_t i = (first > 3 ? first - 3 : 0); i < std::min(first + 6, std::max(a.size(), b.size())); i++)
      printf("  %3zu  A: %-50s  E: %s\n", i, i < a.size() ? a[i].text.c_str() : "-", i < b.size() ? b[i].text.c_str() : "-");
  }
  // Pausen
  int bad = 0;
  double worst = 0;
  for (size_t i = 1; i < n; i++) {
    double ga = (a[i].t0_ns - a[i - 1].t1_ns) / 1e6, gb = (b[i].t0_ns - b[i - 1].t1_ns) / 1e6;
    double d = gb - ga;
    worst = std::max(worst, std::fabs(d));
    if (std::fabs(d) > tol_ms) {
      if (bad < 25)
        printf("  Pause vor %3zu %-28.28s Arduino %9.3f ms  ESPHome %9.3f ms  (%+.3f)\n", i, a[i].text.c_str(), ga, gb, d);
      bad++;
    }
  }
  double ta = (a.back().t1_ns - a.front().t0_ns) / 1e6, tb = (b.back().t1_ns - b.front().t0_ns) / 1e6;
  printf("Pausen: %d von %zu weichen um mehr als %.1f ms ab, groesste Abweichung %.3f ms\n", bad, n ? n - 1 : 0, tol_ms, worst);
  printf("Gesamtdauer: Arduino %.1f ms, ESPHome %.1f ms\n", ta, tb);
  return same;
}

// Neustart vor dem Start des Refresh: es darf kein Befehl aus `verboten` gesendet werden
static bool ohne_start(const char *name, const Run &r, const char *verboten) {
  bool ok = !r.refresh.empty();
  for (auto &e : r.refresh)
    if (e.text.find(verboten) != std::string::npos) ok = false;
  printf("\n=== %s: %zu Ereignisse, letztes: %s\n%s\n", name, r.refresh.size(),
         r.refresh.empty() ? "-" : r.refresh.back().text.c_str(),
         ok ? "Refresh nicht gestartet: ok" : "FEHLER: nichts gesendet oder Refresh gestartet");
  return ok;
}

// Falsche Kennung: Start nur lesend, danach kein einziges Byte an das Panel
static bool gesperrt(const char *name, const Run &r, bool arduino) {
  bool ok = r.refresh.empty() && (arduino ? (!r.begin_ok && !r.display_ok) : r.failed);
  printf("\n=== %s: %s, beim Bildaufbau %zu Ereignisse\n%s\n", name,
         arduino ? (r.begin_ok ? "begin() true" : "begin() false") : (r.failed ? "gesperrt" : "nicht gesperrt"),
         r.refresh.size(), ok ? "Kein Bildaufbau, Hochspannung bleibt aus: ok" : "FEHLER");
  return ok;
}
// Pruefung abgeschaltet: Bildaufbau laeuft trotz falscher Kennung (mit Einschaltbefehl)
static bool laeuft(const char *name, const Run &r, const char *einschalten) {
  bool ok = false;
  for (auto &e : r.refresh)
    if (e.text.find(einschalten) != std::string::npos) ok = true;
  printf("\n=== %s: %zu Ereignisse\n%s\n", name, r.refresh.size(), ok ? "Bildaufbau laeuft: ok" : "FEHLER");
  return ok;
}

int main(int argc, char **argv) {
  uint32_t gap = argc > 1 ? atoi(argv[1]) : 16;
  bool verbose = argc > 2;
  printf("ESPHome-Loop: %u ms zwischen loop()-Aufrufen\n", gap);

  Run a20 = arduino_20(), e20 = esphome_20(gap);
  Run a29 = arduino_29(), e29 = esphome_29(gap);
  Run a35 = arduino_35(), e35 = esphome_35(gap);
  printf("Chip-ID 2,0\": Arduino %06X, ESPHome %06X; 3,5\": Arduino %06X, ESPHome %06X\n", a20.chip, e20.chip,
         a35.chip, e35.chip);

  bool ok = true;
  ok &= compare("2,0\" Start", a20.setup, e20.setup, 1.5);
  ok &= compare("2,0\" Bildaufbau", a20.refresh, e20.refresh, 1.5);
  ok &= compare("2,9\" Start", a29.setup, e29.setup, 1.5);
  ok &= compare("2,9\" Bildaufbau", a29.refresh, e29.refresh, 1.5);
  ok &= compare("3,5\" Start", a35.setup, e35.setup, 1.5);
  ok &= compare("3,5\" Bildaufbau", a35.refresh, e35.refresh, 1.5);
  if (verbose) {
    dump("2,0\" Arduino", a20.refresh);
    dump("2,0\" ESPHome", e20.refresh);
    dump("2,9\" Arduino", a29.refresh);
    dump("2,9\" ESPHome", e29.refresh);
    dump("3,5\" Arduino", a35.refresh);
    dump("3,5\" ESPHome", e35.refresh);
  }

  // Neustart waehrend des Refresh (OTA): muss trotzdem den ganzen Ablauf liefern
  ok &= compare("2,0\" Neustart 5 s nach Start", a20.refresh, esphome_20(gap, 5000).refresh, 1.5);
  ok &= compare("2,9\" Neustart 5 s nach Start", a29.refresh, esphome_29(gap, 5000).refresh, 1.5);
  ok &= compare("3,5\" Neustart 10 s nach Start", a35.refresh, esphome_35(gap, 10000).refresh, 1.5);
  // Neustart, waehrend noch Bilddaten gesendet werden: Refresh darf nicht starten.
  // Zeitpunkte gelten fuer 16 ms loop()-Takt, deshalb hier immer mit 16 ms.
  ok &= ohne_start("2,0\" Neustart nach 130 ms", esphome_20(16, 130), "C 04");
  ok &= ohne_start("2,9\" Neustart nach 250 ms", esphome_29(16, 250), "C 22");
  ok &= ohne_start("3,5\" Neustart nach 160 ms", esphome_35(16, 160), "C 04");

  // Falsche Kennung: weder Arduino noch ESPHome duerfen die Hochspannung einschalten
  ok &= gesperrt("2,0\" Arduino, Chip-ID 4C0602 (3,5\")", arduino_20(0x4C0602), true);
  ok &= gesperrt("2,0\" Arduino, Chip-ID 00006E (2,9\")", arduino_20(0x00006E), true);
  ok &= gesperrt("3,5\" Arduino, Chip-ID 480101 (2,0\")", arduino_35(0x480101), true);
  ok &= gesperrt("2,9\" Arduino, User-ID ohne PTY", arduino_29(USER_ID_FREMD), true);
  ok &= gesperrt("2,0\" ESPHome, Chip-ID 4C0602 (3,5\")", esphome_20(gap, 0, 0x4C0602), false);
  ok &= gesperrt("2,0\" ESPHome, Chip-ID 00006E (2,9\")", esphome_20(gap, 0, 0x00006E), false);
  ok &= gesperrt("3,5\" ESPHome, Chip-ID 480101 (2,0\")", esphome_35(gap, 0, 0x480101), false);
  ok &= gesperrt("2,9\" ESPHome, User-ID ohne PTY", esphome_29(gap, 0, USER_ID_FREMD), false);
  // Notausgang: Pruefung abgeschaltet
  ok &= laeuft("2,0\" Arduino, skipIdCheck(), Chip-ID 123456", arduino_20(0x123456, true), "C 04");
  ok &= laeuft("2,9\" Arduino, skipIdCheck(), User-ID ohne PTY", arduino_29(USER_ID_FREMD, true), "C 22");
  ok &= laeuft("2,0\" ESPHome, skip_id_check, Chip-ID 123456", esphome_20(gap, 0, 0x123456, true), "C 04");
  ok &= laeuft("2,9\" ESPHome, skip_id_check, User-ID ohne PTY", esphome_29(gap, 0, USER_ID_FREMD, true), "C 22");
  return ok ? 0 : 1;
}
