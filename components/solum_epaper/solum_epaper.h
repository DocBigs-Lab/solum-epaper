// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
// Gemeinsame Basis der ESPHome-Treiber fuer die Panels aus Solum-Preisschildern.
//
// Der Bildaufbau laeuft nicht blockierend: update() zeichnet den Puffer und das
// Modell legt eine Liste von Schritten an (Befehle, Wartezeiten, BUSY abwarten),
// die loop() nach und nach abarbeitet. So bleiben WLAN und API waehrend des
// Refresh (15 bis 85 s) erreichbar.
//
// CLK und DIN laufen per Bit-Bang: DIN ist bidirektional, ueber sie liefert das
// Panel Chip-ID bzw. User-ID zurueck (3-Draht-SPI). So braucht die Komponente nur
// die GPIO-Schnittstelle von ESPHome und laeuft mit Arduino und ESP-IDF.
#pragma once

#include <initializer_list>
#include <vector>

#include "esphome/components/display/display_buffer.h"
#include "esphome/core/automation.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"

namespace esphome::solum_epaper {

// Farbe auf dem Panel. Panels ohne Gelb zeichnen Gelb weiss.
enum class Ink : uint8_t { WHITE, BLACK, RED, YELLOW };

class SolumEpaperBase : public display::DisplayBuffer {
 public:
  // buffer_bytes: Groesse jeder Ebene; planes: 1 (2 Bit pro Pixel) oder 2 (Schwarz/Weiss + Rot).
  // busy_active_high: false = BUSY LOW heisst beschaeftigt (UC-Controller), true = HIGH (SSD16xx).
  SolumEpaperBase(const char *name, int width, int height, uint32_t buffer_bytes, uint8_t planes,
                  bool busy_active_high)
      : name_(name),
        width_(width),
        height_(height),
        buffer_bytes_(buffer_bytes),
        planes_(planes),
        busy_active_high_(busy_active_high) {}

  void set_clk_pin(InternalGPIOPin *pin) { this->clk_pin_ = pin; }
  void set_mosi_pin(InternalGPIOPin *pin) { this->mosi_pin_ = pin; }
  void set_cs_pin(GPIOPin *pin) { this->cs_pin_ = pin; }
  void set_dc_pin(GPIOPin *pin) { this->dc_pin_ = pin; }
  void set_reset_pin(GPIOPin *pin) { this->reset_pin_ = pin; }
  void set_busy_pin(GPIOPin *pin) { this->busy_pin_ = pin; }
  // Notausgang fuer unbekannte Varianten: Kennung nicht pruefen (auf eigenes Risiko)
  void set_skip_id_check(bool skip) { this->skip_id_check_ = skip; }

  // true, solange ein Bildaufbau laeuft.
  bool is_refreshing() const { return this->running_; }
  // Dauer des letzten Refresh (nur die Phase nach dem Startbefehl) in ms.
  uint32_t last_refresh_ms() const { return this->last_refresh_ms_; }
  // Kennung, gelesen beim Start (0x70 bei 2,0" und 3,5"; 0 beim 2,9").
  uint32_t chip_id() const { return this->chip_id_; }

  void add_on_refresh_done_callback(std::function<void(bool)> &&cb) {
    this->refresh_done_callback_.add(std::move(cb));
  }

  void setup() override;
  void loop() override;
  // Vor Neustart (OTA-Update, Neustart aus Home Assistant) und Deep Sleep:
  // laufenden Refresh nicht abbrechen, siehe solum_epaper.cpp.
  void on_shutdown() override;
  void update() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::PROCESSOR; }

  display::DisplayType get_display_type() override { return display::DisplayType::DISPLAY_TYPE_COLOR; }
  void fill(Color color) override;
  // Wie bei echtem Papier: loeschen heisst weiss
  void clear() override { this->fill(display::COLOR_ON); }

 protected:
  int get_width_internal() override { return this->width_; }
  int get_height_internal() override { return this->height_; }
  void draw_absolute_pixel_internal(int x, int y, Color color) override;

  // ---- Vom Modell zu liefern ----
  // Pixel (x, y) im Panelformat setzen. true, wenn sich der Puffer geaendert hat.
  virtual bool set_ink_(int x, int y, Ink ink) = 0;
  // Ganzen Puffer (auch unsichtbare Bereiche) mit einer Farbe fuellen.
  virtual void fill_ink_(Ink ink) = 0;
  // Nach dem Einrichten der Pins: Kennung lesen (blockierend, nur lesen).
  // true, wenn sie zum Modell passt. Sonst sperrt setup() die Komponente,
  // es gibt keinen Bildaufbau und keine Hochspannung (ausser skip_id_check).
  virtual bool init_panel_() = 0;
  // Schrittliste fuer einen kompletten Bildaufbau anlegen.
  virtual void build_refresh_ops_() = 0;
  // Zusaetzliche Zeilen fuer dump_config().
  virtual void dump_panel_config_() {}

  // ---- Schrittliste ----
  enum OpKind : uint8_t { OP_PIN, OP_CMD, OP_DELAY_MS, OP_WAIT_BUSY, OP_MARK, OP_CRITICAL };
  enum PinId : uint8_t { PIN_RST, PIN_CS, PIN_DC };
  enum : uint8_t { MARK_REFRESH_START = 0, MARK_REFRESH_END = 1 };
  struct Op {
    OpKind kind;
    uint8_t a;       // Befehl, Pin-ID, Marke oder "zaehlt fuer ok"
    uint8_t inl[4];  // kurze Befehlsdaten (wenn ptr == nullptr)
    uint32_t n;      // Laenge, Pegel, Wartezeit oder Timeout
    const uint8_t *ptr;
  };
  void op_pin_(PinId pin, bool level) { this->ops_.push_back({OP_PIN, pin, {}, level, nullptr}); }
  // data muss bis zum Ende des Bildaufbaus gueltig bleiben (Puffer, static const)
  void op_cmd_(uint8_t cmd, const uint8_t *data, uint32_t len) { this->ops_.push_back({OP_CMD, cmd, {}, len, data}); }
  // Befehl mit bis zu vier Datenbytes
  void op_cmd_(uint8_t cmd, std::initializer_list<uint8_t> data);
  void op_delay_ms_(uint32_t ms) { this->ops_.push_back({OP_DELAY_MS, 0, {}, ms, nullptr}); }
  // counts = Timeout macht den Bildaufbau zum Fehler (ok = false)
  void op_wait_busy_(uint32_t timeout_ms, bool counts) {
    this->ops_.push_back({OP_WAIT_BUSY, counts, {}, timeout_ms, nullptr});
  }
  void op_mark_(uint8_t mark) { this->ops_.push_back({OP_MARK, mark, {}, 0, nullptr}); }
  // Abschnitt am Stueck ausfuehren (blockierend, Wartezeiten exakt wie im
  // Arduino-Treiber), fuer das Einschalten und den Start des Refresh. Der
  // erste kritische Abschnitt markiert ausserdem den Punkt, ab dem ein
  // Neustart den Bildaufbau zu Ende fuehrt (on_shutdown).
  void op_critical_(bool on) { this->ops_.push_back({OP_CRITICAL, on, {}, 0, nullptr}); }
  // Reset wie in den Arduino-Treibern (5/10/10 ms)
  void op_reset_();

  // ---- Bit-Bang ----
  void bb_write_(uint8_t v, bool slow = false);
  uint8_t bb_read_();
  void hardware_reset_blocking_();
  // BUSY blockierend abwarten (nur beim Start). false bei Timeout.
  bool wait_busy_blocking_(uint32_t timeout_ms);
  // Befehl am Stueck senden (nur beim Start).
  void send_blocking_(uint8_t cmd);
  // Lesebefehl senden, danach DIN auf Eingang. CS bleibt LOW, Ende mit bb_read_end_().
  void bb_read_begin_(uint8_t cmd);
  void bb_read_end_();
  bool busy_() { return this->busy_pin_->digital_read() == this->busy_active_high_; }

  const char *name_;
  const int width_;
  const int height_;
  const uint32_t buffer_bytes_;
  const uint8_t planes_;
  const bool busy_active_high_;

  InternalGPIOPin *clk_pin_{nullptr};
  InternalGPIOPin *mosi_pin_{nullptr};
  GPIOPin *cs_pin_{nullptr};
  GPIOPin *dc_pin_{nullptr};
  GPIOPin *reset_pin_{nullptr};
  GPIOPin *busy_pin_{nullptr};

  uint8_t *buf_{nullptr};   // 2 Bit pro Pixel bzw. Ebene Schwarz/Weiss
  uint8_t *buf2_{nullptr};  // Ebene Rot (nur bei planes_ == 2)
  uint32_t chip_id_{0};
  bool ready_{false};
  bool skip_id_check_{false};
  bool kennung_ok_{false};

  std::vector<Op> ops_;

 private:
  void start_refresh_();
  void finish_refresh_();
  bool run_op_(const Op &op);
  // Restliche Schritte am Stueck ausfuehren (blockierend, Watchdog wird gefuettert).
  void run_rest_blocking_();
  GPIOPin *pin_(uint8_t id) const;

  size_t op_idx_{0};
  uint32_t op_pos_{0};  // Fortschritt innerhalb eines Schritts (Bytes)
  bool op_started_{false};
  bool critical_{false};
  bool hochspannung_{false};  // Einschalten bzw. Refresh hat begonnen
  uint32_t op_t0_{0};
  uint32_t op_us_{0};  // reine Sendezeit eines grossen Datenblocks (us)
  bool frei_{false};
  uint32_t frei_seit_{0};
  bool running_{false};
  bool pending_{false};
  bool geaendert_{true};  // Puffer seit dem letzten Refresh-Start geaendert
  bool ok_{true};
  uint32_t refresh_t0_{0};
  uint32_t update_t0_{0};
  uint32_t last_refresh_ms_{0};

  CallbackManager<void(bool)> refresh_done_callback_;
};

class RefreshDoneTrigger : public Trigger<bool> {
 public:
  explicit RefreshDoneTrigger(SolumEpaperBase *parent) {
    parent->add_on_refresh_done_callback([this](bool ok) { this->trigger(ok); });
  }
};

}  // namespace esphome::solum_epaper
