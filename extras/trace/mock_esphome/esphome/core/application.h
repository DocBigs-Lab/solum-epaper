#pragma once
// Nachbildung: Watchdog gibt es auf dem Rechner nicht.
namespace esphome {
struct Application {
  void feed_wdt() {}
};
inline Application App;
}  // namespace esphome
