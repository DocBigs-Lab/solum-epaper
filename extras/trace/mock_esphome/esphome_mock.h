// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
#pragma once
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <vector>
#include "../sim.h"

#define HOT
#define LOG_STR(x) (x)
extern bool g_log;
#define ESP_LOGE(tag, ...) do { if (g_log) { fprintf(stderr, "  [E][%s] ", tag); fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); } } while (0)
#define ESP_LOGW(tag, ...) do { if (g_log) { fprintf(stderr, "  [W][%s] ", tag); fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); } } while (0)
#define ESP_LOGI(tag, ...) do { if (g_log) { fprintf(stderr, "  [I][%s] ", tag); fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); } } while (0)
#define ESP_LOGD(tag, ...) do { if (g_log) { fprintf(stderr, "  [D][%s] ", tag); fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); } } while (0)
#define ESP_LOGV(tag, ...) do { (void) (tag); } while (0)
#define ESP_LOGCONFIG(tag, ...) do { (void) (tag); } while (0)
#define LOG_PIN(p, x) do {} while (0)
#define LOG_DISPLAY(a, b, c) do {} while (0)
#define LOG_UPDATE_INTERVAL(x) do {} while (0)

namespace esphome {

inline uint32_t millis() { return (uint32_t) (sim::now_ns() / 1000000ull); }
inline uint32_t micros() { return (uint32_t) (sim::now_ns() / 1000ull); }
inline void delay(uint32_t ms) { sim::advance_ns((uint64_t) ms * 1000000ull); }
inline void delayMicroseconds(uint32_t us) { sim::advance_ns((uint64_t) us * 1000ull); }

namespace setup_priority { inline constexpr float PROCESSOR = 400.0f; }

namespace gpio {
enum Flags : uint8_t { FLAG_NONE = 0, FLAG_INPUT = 1, FLAG_OUTPUT = 2, FLAG_PULLUP = 8 };
inline Flags operator|(Flags a, Flags b) { return Flags((uint8_t) a | (uint8_t) b); }
}  // namespace gpio

class GPIOPin {
 public:
  virtual ~GPIOPin() = default;
  virtual void setup() = 0;
  virtual void pin_mode(gpio::Flags f) = 0;
  virtual bool digital_read() = 0;
  virtual void digital_write(bool v) = 0;
};
class InternalGPIOPin : public GPIOPin {};
class SimPin : public InternalGPIOPin {
 public:
  SimPin(int pin, bool input) : pin_(pin), input_(input) {}
  void setup() override { sim::pin_mode(pin_, input_); }
  void pin_mode(gpio::Flags f) override { sim::pin_mode(pin_, (f & gpio::FLAG_INPUT) != 0); }
  bool digital_read() override { return sim::read(pin_); }
  void digital_write(bool v) override { sim::write(pin_, v); }
 private:
  int pin_;
  bool input_;
};

struct Color {
  uint8_t r{0}, g{0}, b{0}, w{0};
  constexpr Color() = default;
  constexpr Color(uint8_t r_, uint8_t g_, uint8_t b_, uint8_t w_ = 0) : r(r_), g(g_), b(b_), w(w_) {}
};

template<typename T> class RAMAllocator {
 public:
  T *allocate(size_t n) { return (T *) calloc(n, sizeof(T)); }
};

template<typename F> class CallbackManager;
template<typename... Ts> class CallbackManager<void(Ts...)> {
 public:
  void add(std::function<void(Ts...)> &&f) { cbs_.push_back(std::move(f)); }
  void call(Ts... args) { for (auto &f : cbs_) f(args...); }
 private:
  std::vector<std::function<void(Ts...)>> cbs_;
};

template<typename... Ts> class Trigger {
 public:
  void trigger(Ts... args) {}
};

class Component {
 public:
  virtual ~Component() = default;
  virtual void setup() {}
  virtual void loop() {}
  virtual void dump_config() {}
  virtual void on_shutdown() {}
  virtual float get_setup_priority() const { return 0; }
  void mark_failed(const char *msg) { failed_ = true; fprintf(stderr, "  mark_failed: %s\n", msg); }
  bool is_failed() const { return failed_; }
  void enable_loop() {}
  void disable_loop() {}
  bool failed_{false};
};
class PollingComponent : public Component {
 public:
  virtual void update() = 0;
};

namespace display {
enum class DisplayType { DISPLAY_TYPE_BINARY, DISPLAY_TYPE_COLOR };
inline constexpr Color COLOR_OFF(0, 0, 0, 0);
inline constexpr Color COLOR_ON(255, 255, 255, 255);
struct Clip { bool is_set() const { return false; } };
class Display : public PollingComponent {
 public:
  virtual void fill(Color c) {
    for (int y = 0; y < get_height_internal(); y++)
      for (int x = 0; x < get_width_internal(); x++) draw_pixel_at(x, y, c);
  }
  virtual void clear() { fill(COLOR_OFF); }
  virtual DisplayType get_display_type() = 0;
  virtual void draw_pixel_at(int x, int y, Color c) = 0;
  Clip get_clipping() { return {}; }
  struct Writer {
    std::function<void(Display &)> f;
    Writer &operator=(std::function<void(Display &)> g) { f = std::move(g); return *this; }
    bool has_value() const { return static_cast<bool>(f); }
    void operator()(Display &d) const { f(d); }
  };
  Writer writer_;
 protected:
  void *page_{nullptr};
  bool show_test_card_{false};
  void do_update_() {
    clear();
    if (writer_.has_value()) writer_(*this);
  }
  virtual int get_width_internal() = 0;
  virtual int get_height_internal() = 0;
};
class DisplayBuffer : public Display {
 public:
  void draw_pixel_at(int x, int y, Color c) override { draw_absolute_pixel_internal(x, y, c); }
 protected:
  virtual void draw_absolute_pixel_internal(int x, int y, Color color) = 0;
  uint8_t *buffer_{nullptr};
};
}  // namespace display
}  // namespace esphome
