// SPDX-License-Identifier: MIT
// Copyright (c) 2026 DocBigs-Lab
#include "solum_epaper.h"

#include <cstring>

#include "esphome/core/application.h"
#include "esphome/core/log.h"

namespace esphome::solum_epaper {

static const char *const TAG = "solum_epaper";

// BUSY gilt erst als frei, wenn es so lange ununterbrochen frei ist (ms).
static constexpr uint32_t BUSY_STABLE_MS = 50;
// So lange darf loop() hoechstens am Stueck arbeiten (ms).
static constexpr uint32_t LOOP_BUDGET_MS = 10;

// ---------- Farben ----------------------------------------------------------
// Naechste der vier Panelfarben (quadratischer RGB-Abstand). Grau bis 127
// wird schwarz, darueber weiss; Orange wird gelb. COLOR_ON = weiss,
// COLOR_OFF = schwarz.

static Ink color_to_ink(Color c) {
  struct Ref {
    Ink ink;
    int r, g, b;
  };
  static const Ref REFS[] = {
      {Ink::WHITE, 255, 255, 255}, {Ink::BLACK, 0, 0, 0}, {Ink::RED, 255, 0, 0}, {Ink::YELLOW, 255, 255, 0}};
  Ink best = Ink::WHITE;
  int32_t best_d = INT32_MAX;
  for (const auto &ref : REFS) {
    const int32_t dr = c.r - ref.r, dg = c.g - ref.g, db = c.b - ref.b;
    const int32_t d = dr * dr + dg * dg + db * db;
    if (d < best_d) {
      best_d = d;
      best = ref.ink;
    }
  }
  return best;
}

// ---------- Setup -----------------------------------------------------------

void SolumEpaperBase::setup() {
  RAMAllocator<uint8_t> allocator;
  this->buf_ = allocator.allocate(this->buffer_bytes_);
  if (this->planes_ == 2)
    this->buf2_ = allocator.allocate(this->buffer_bytes_);
  if (this->buf_ == nullptr || (this->planes_ == 2 && this->buf2_ == nullptr)) {
    ESP_LOGE(TAG, "Kein Speicher fuer den Bildpuffer (%u x %" PRIu32 " Byte)", this->planes_, this->buffer_bytes_);
    this->buf_ = this->buf2_ = nullptr;
    this->mark_failed(LOG_STR("Kein Speicher fuer den Bildpuffer"));
    return;
  }
  this->buffer_ = this->buf_;
  this->clear();

  this->busy_pin_->setup();
  this->reset_pin_->setup();
  this->reset_pin_->digital_write(true);
  this->dc_pin_->setup();
  this->dc_pin_->digital_write(true);
  this->cs_pin_->setup();
  this->cs_pin_->digital_write(true);
  this->clk_pin_->setup();
  this->clk_pin_->digital_write(false);
  this->mosi_pin_->setup();

  // Blockiert einmalig (Reset, Lesen), danach laeuft alles ueber loop().
  // Passt die Kennung nicht zum Modell, wird die Komponente gesperrt: kein
  // Bildaufbau, die Hochspannung des Panels wird nie eingeschaltet.
  this->kennung_ok_ = this->init_panel_();
  if (!this->kennung_ok_) {
    if (!this->skip_id_check_) {
      ESP_LOGE(TAG, "Panel passt nicht zu %s: kein Bildaufbau, Hochspannung bleibt aus. "
                    "Panel, Verkabelung und model pruefen (skip_id_check: true schaltet die Pruefung ab, "
                    "auf eigenes Risiko)",
               this->name_);
      this->mark_failed(LOG_STR("Panel passt nicht zum Modell"));
      return;
    }
    ESP_LOGW(TAG, "Kennung passt nicht, Pruefung mit skip_id_check abgeschaltet");
  }
  this->ready_ = true;
  this->disable_loop();
}

void SolumEpaperBase::dump_config() {
  LOG_DISPLAY("", "Solum E-Paper", this);
  ESP_LOGCONFIG(TAG, "  Modell: %s", this->name_);
  LOG_PIN("  CLK Pin: ", this->clk_pin_);
  LOG_PIN("  MOSI Pin: ", this->mosi_pin_);
  LOG_PIN("  CS Pin: ", this->cs_pin_);
  LOG_PIN("  DC Pin: ", this->dc_pin_);
  LOG_PIN("  Reset Pin: ", this->reset_pin_);
  LOG_PIN("  Busy Pin: ", this->busy_pin_);
  this->dump_panel_config_();
  ESP_LOGCONFIG(TAG, "  Kennung: %s", this->kennung_ok_       ? "passt"
                                       : this->skip_id_check_ ? "passt NICHT (skip_id_check)"
                                                              : "passt NICHT, gesperrt");
  LOG_UPDATE_INTERVAL(this);
}

// ---------- Zeichnen --------------------------------------------------------

// Die Drehung (rotation:) erledigt DisplayBuffer vor diesem Aufruf.
void HOT SolumEpaperBase::draw_absolute_pixel_internal(int x, int y, Color color) {
  if (x < 0 || y < 0 || x >= this->width_ || y >= this->height_)
    return;
  if (this->set_ink_(x, y, color_to_ink(color)))
    this->geaendert_ = true;
}

void SolumEpaperBase::fill(Color color) {
  if (this->buf_ == nullptr)
    return;
  if (this->get_clipping().is_set()) {
    Display::fill(color);
    return;
  }
  this->fill_ink_(color_to_ink(color));
  this->geaendert_ = true;
}

// ---------- Ablauf ----------------------------------------------------------

void SolumEpaperBase::update() {
  if (!this->ready_)
    return;
  // Zeichnet ein anderer (LVGL), ruft er update() auch ohne Aenderung auf:
  // LVGL 9 meldet jeden Lauf seines Zeichen-Timers als fertig. Dann keinen
  // Refresh, das Panel zeigt schon dieses Bild.
  const bool eigenes_bild = this->writer_.has_value() || this->page_ != nullptr || this->show_test_card_;
  if (!eigenes_bild && !this->geaendert_) {
    ESP_LOGV(TAG, "Bild unveraendert, kein Refresh");
    return;
  }
  if (this->running_) {
    // Puffer wird gerade gesendet: erst danach neu zeichnen
    this->pending_ = true;
    ESP_LOGD(TAG, "Refresh laeuft noch, neues Bild folgt danach");
    return;
  }
  this->update_t0_ = millis();
  this->geaendert_ = false;  // ab hier Aenderungen fuer das naechste Bild
  this->do_update_();
  this->start_refresh_();
}

void SolumEpaperBase::start_refresh_() {
  this->ops_.clear();
  this->build_refresh_ops_();
  this->op_idx_ = 0;
  this->op_pos_ = 0;
  this->op_started_ = false;
  this->critical_ = false;
  this->hochspannung_ = false;
  this->ok_ = true;
  this->running_ = true;
  ESP_LOGD(TAG, "Bildaufbau gestartet (%u Schritte)", (unsigned) this->ops_.size());
  this->enable_loop();
}

void SolumEpaperBase::loop() {
  if (!this->running_) {
    if (this->pending_) {
      this->pending_ = false;
      this->update();
    } else {
      this->disable_loop();
    }
    return;
  }
  const uint32_t t0 = millis();
  while (this->op_idx_ < this->ops_.size()) {
    if (!this->run_op_(this->ops_[this->op_idx_])) {
      if (!this->critical_)
        return;  // Schritt wartet noch, naechstes loop() macht weiter
      // Im kritischen Abschnitt hier warten, Watchdog fuettern
      App.feed_wdt();
      delay(1);
      continue;
    }
    this->op_idx_++;
    this->op_pos_ = 0;
    this->op_started_ = false;
    if (!this->critical_ && millis() - t0 >= LOOP_BUDGET_MS)
      return;
  }
  this->finish_refresh_();
}

void SolumEpaperBase::run_rest_blocking_() {
  while (this->op_idx_ < this->ops_.size()) {
    if (!this->run_op_(this->ops_[this->op_idx_])) {
      App.feed_wdt();
      delay(1);
      continue;
    }
    this->op_idx_++;
    this->op_pos_ = 0;
    this->op_started_ = false;
  }
}

// ESPHome ruft on_shutdown() vor jedem Neustart (OTA-Update, Neustart aus Home
// Assistant, restart-Schalter) und vor Deep Sleep auf. Ein Refresh darf nicht
// mittendrin enden (bei den SES-Panels fiel danach ein Panel aus). Deshalb:
//  - Refresh noch nicht gestartet (Bilddaten werden gesendet): abbrechen.
//  - Refresh gestartet: am Stueck zu Ende fuehren, mit Ausschalten bzw. Deep
//    Sleep des Controllers. Der Neustart wartet dann bis zum Ende des Refresh
//    (2,9" ca. 15 s, 2,0" ca. 22 s, 3,5" ca. 85 s).
// Gegen Trennen der Stromversorgung hilft das nicht.
void SolumEpaperBase::on_shutdown() {
  if (!this->running_)
    return;
  if (!this->hochspannung_) {
    ESP_LOGW(TAG, "Neustart: Bildaufbau vor dem Start des Refresh abgebrochen");
    this->cs_pin_->digital_write(true);
    this->dc_pin_->digital_write(true);
    this->running_ = false;
    this->pending_ = false;
    this->ops_.clear();
    return;
  }
  ESP_LOGW(TAG, "Neustart waehrend des Refresh: Bildaufbau wird zu Ende gefuehrt");
  this->critical_ = true;  // Wartezeiten am Stueck, wie im kritischen Abschnitt
  this->run_rest_blocking_();
  this->running_ = false;
  this->pending_ = false;
  this->ops_.clear();
  ESP_LOGW(TAG, "Bildaufbau beendet (Refresh %" PRIu32 " ms), Neustart folgt", this->last_refresh_ms_);
}

void SolumEpaperBase::finish_refresh_() {
  this->running_ = false;
  this->ops_.clear();
  this->ops_.shrink_to_fit();
  const uint32_t total = millis() - this->update_t0_;
  if (this->ok_) {
    ESP_LOGI(TAG, "Bild aktualisiert: Refresh %" PRIu32 " ms, gesamt %" PRIu32 " ms", this->last_refresh_ms_, total);
  } else {
    ESP_LOGW(TAG, "Bildaufbau mit BUSY-Timeout beendet (gesamt %" PRIu32 " ms)", total);
  }
  this->refresh_done_callback_.call(this->ok_);
}

GPIOPin *SolumEpaperBase::pin_(uint8_t id) const {
  switch (id) {
    case PIN_RST:
      return this->reset_pin_;
    case PIN_CS:
      return this->cs_pin_;
    default:
      return this->dc_pin_;
  }
}

void SolumEpaperBase::op_cmd_(uint8_t cmd, std::initializer_list<uint8_t> data) {
  Op op{OP_CMD, cmd, {}, (uint32_t) data.size(), nullptr};
  uint32_t i = 0;
  for (uint8_t d : data) {
    if (i < sizeof(op.inl))
      op.inl[i] = d;
    i++;
  }
  if (op.n > sizeof(op.inl))
    op.n = sizeof(op.inl);
  this->ops_.push_back(op);
}

// Fuehrt einen Schritt aus. false = noch nicht fertig, im naechsten loop() weiter.
bool SolumEpaperBase::run_op_(const Op &op) {
  switch (op.kind) {
    case OP_PIN:
      this->pin_(op.a)->digital_write(op.n != 0);
      return true;

    case OP_CMD: {
      if (!this->op_started_) {
        this->op_started_ = true;
        this->op_us_ = 0;
        this->dc_pin_->digital_write(false);
        this->cs_pin_->digital_write(false);
        this->bb_write_(op.a);
        this->cs_pin_->digital_write(true);
        this->dc_pin_->digital_write(true);
        if (op.n == 0)
          return true;
        this->cs_pin_->digital_write(false);
      }
      // Grosse Datenbloecke (Bild) in Portionen senden, CS bleibt dabei LOW
      const uint8_t *d = op.ptr != nullptr ? op.ptr : op.inl;
      const uint32_t t0 = millis();
      const uint32_t us0 = micros();
      while (this->op_pos_ < op.n) {
        this->bb_write_(d[this->op_pos_++]);
        if ((this->op_pos_ & 63) == 0 && millis() - t0 >= LOOP_BUDGET_MS) {
          this->op_us_ += micros() - us0;
          return false;
        }
      }
      this->op_us_ += micros() - us0;
      this->cs_pin_->digital_write(true);
      if (op.n >= 1024 && this->op_us_ > 0) {
        ESP_LOGD(TAG, "Befehl 0x%02X: %" PRIu32 " Byte in %" PRIu32 " ms, Takt ca. %" PRIu32 " kHz", op.a, op.n,
                 this->op_us_ / 1000, (uint32_t) ((uint64_t) op.n * 8 * 1000 / this->op_us_));
      }
      return true;
    }

    case OP_DELAY_MS:
      if (this->critical_) {
        delay(op.n);
        return true;
      }
      if (!this->op_started_) {
        this->op_started_ = true;
        this->op_t0_ = millis();
      }
      return millis() - this->op_t0_ >= op.n;

    case OP_WAIT_BUSY: {
      if (!this->op_started_) {
        this->op_started_ = true;
        this->op_t0_ = millis();
        this->frei_ = false;
      }
      // Erst nach BUSY_STABLE_MS ununterbrochen frei fertig. Im kritischen
      // Abschnitt sofort, wie im Arduino-Treiber (kein Abstand zwischen
      // Einschalten und Start des Refresh).
      if (!this->busy_()) {
        if (this->critical_)
          return true;
        if (!this->frei_) {
          this->frei_ = true;
          this->frei_seit_ = millis();
        }
        return millis() - this->frei_seit_ >= BUSY_STABLE_MS;
      }
      this->frei_ = false;
      if (millis() - this->op_t0_ > op.n) {
        ESP_LOGW(TAG, "BUSY-Timeout nach %" PRIu32 " ms", op.n);
        if (op.a)
          this->ok_ = false;
        return true;
      }
      return false;
    }

    case OP_CRITICAL:
      this->critical_ = op.a != 0;
      if (this->critical_)
        this->hochspannung_ = true;  // erster kritischer Abschnitt = Einschalten
      return true;

    case OP_MARK:
      if (op.a == MARK_REFRESH_START) {
        this->refresh_t0_ = millis();
      } else {
        this->last_refresh_ms_ = millis() - this->refresh_t0_;
      }
      return true;
  }
  return true;
}

void SolumEpaperBase::op_reset_() {
  this->op_pin_(PIN_RST, true);
  this->op_delay_ms_(5);
  this->op_pin_(PIN_RST, false);
  this->op_delay_ms_(10);
  this->op_pin_(PIN_RST, true);
  this->op_delay_ms_(10);
}

// ---------- Blockierende Helfer (nur beim Start) ------------------------------

void SolumEpaperBase::hardware_reset_blocking_() {
  this->reset_pin_->digital_write(true);
  delay(5);
  this->reset_pin_->digital_write(false);
  delay(10);
  this->reset_pin_->digital_write(true);
  delay(10);
}

bool SolumEpaperBase::wait_busy_blocking_(uint32_t timeout_ms) {
  const uint32_t t0 = millis();
  delay(1);
  while (this->busy_()) {
    if (millis() - t0 > timeout_ms)
      return false;
    App.feed_wdt();
    delay(5);
  }
  return true;
}

void SolumEpaperBase::send_blocking_(uint8_t cmd) {
  this->dc_pin_->digital_write(false);
  this->cs_pin_->digital_write(false);
  this->bb_write_(cmd);
  this->cs_pin_->digital_write(true);
  this->dc_pin_->digital_write(true);
}

// ---------- Bit-Bang (bidirektionale Datenleitung) ----------------------------

// slow = Takt wie in den Arduino-Treibern beim Lesen (je 1 us).
// Sonst ohne Pausen: gemessen ca. 800 kHz auf dem ESP32.
void HOT SolumEpaperBase::bb_write_(uint8_t v, bool slow) {
  for (int b = 7; b >= 0; b--) {
    this->clk_pin_->digital_write(false);
    this->mosi_pin_->digital_write((v >> b) & 1);
    if (slow)
      delayMicroseconds(1);
    this->clk_pin_->digital_write(true);
    if (slow)
      delayMicroseconds(1);
  }
  this->clk_pin_->digital_write(false);
}

uint8_t SolumEpaperBase::bb_read_() {
  uint8_t v = 0;
  for (int b = 0; b < 8; b++) {
    this->clk_pin_->digital_write(false);
    delayMicroseconds(1);
    this->clk_pin_->digital_write(true);
    delayMicroseconds(1);
    v = (uint8_t) ((v << 1) | (this->mosi_pin_->digital_read() ? 1 : 0));
  }
  return v;
}

void SolumEpaperBase::bb_read_begin_(uint8_t cmd) {
  this->mosi_pin_->pin_mode(gpio::FLAG_OUTPUT);
  this->clk_pin_->digital_write(false);
  this->cs_pin_->digital_write(false);
  this->dc_pin_->digital_write(false);
  this->bb_write_(cmd, true);
  this->dc_pin_->digital_write(true);
  this->mosi_pin_->pin_mode(gpio::FLAG_INPUT | gpio::FLAG_PULLUP);
  delayMicroseconds(2);
}

void SolumEpaperBase::bb_read_end_() {
  this->clk_pin_->digital_write(false);
  this->cs_pin_->digital_write(true);
  this->mosi_pin_->pin_mode(gpio::FLAG_OUTPUT);
}

}  // namespace esphome::solum_epaper
