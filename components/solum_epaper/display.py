# SPDX-License-Identifier: MIT
# Copyright (c) 2026 DocBigs-Lab
from esphome import automation, pins
import esphome.codegen as cg
from esphome.components import display
from esphome.components.display import CONF_SHOW_TEST_CARD
import esphome.config_validation as cv
from esphome.const import (
    CONF_BUSY_PIN,
    CONF_CLK_PIN,
    CONF_CS_PIN,
    CONF_DC_PIN,
    CONF_ID,
    CONF_LAMBDA,
    CONF_MODEL,
    CONF_MOSI_PIN,
    CONF_PAGES,
    CONF_RESET_PIN,
    CONF_TRIGGER_ID,
    CONF_UPDATE_INTERVAL,
)

CONF_ON_REFRESH_DONE = "on_refresh_done"
CONF_SKIP_ID_CHECK = "skip_id_check"

solum_epaper_ns = cg.esphome_ns.namespace("solum_epaper")
SolumEpaperBase = solum_epaper_ns.class_(
    "SolumEpaperBase", cg.PollingComponent, display.DisplayBuffer
)
SolumEpaper20 = solum_epaper_ns.class_("SolumEpaper20", SolumEpaperBase)
SolumEpaper29 = solum_epaper_ns.class_("SolumEpaper29", SolumEpaperBase)
SolumEpaper35 = solum_epaper_ns.class_("SolumEpaper35", SolumEpaperBase)
RefreshDoneTrigger = solum_epaper_ns.class_(
    "RefreshDoneTrigger", automation.Trigger.template(cg.bool_)
)

BASE_SCHEMA = display.FULL_DISPLAY_SCHEMA.extend(
    {
        # CLK und MOSI laufen per Bit-Bang: MOSI ist zugleich die Datenleitung,
        # ueber die das Panel seine Kennung zurueckliefert (3-Draht-SPI).
        cv.Required(CONF_CLK_PIN): pins.internal_gpio_output_pin_schema,
        cv.Required(CONF_MOSI_PIN): pins.internal_gpio_output_pin_schema,
        cv.Required(CONF_CS_PIN): pins.gpio_output_pin_schema,
        cv.Required(CONF_DC_PIN): pins.gpio_output_pin_schema,
        cv.Required(CONF_RESET_PIN): pins.gpio_output_pin_schema,
        cv.Required(CONF_BUSY_PIN): pins.gpio_input_pin_schema,
        # Standard: 15min, mit LVGL never (LVGL stoesst den Refresh selbst an)
        cv.Optional(CONF_UPDATE_INTERVAL): cv.All(
            cv.update_interval,
            cv.Range(min=cv.TimePeriod(seconds=60)),
        ),
        # Notausgang fuer unbekannte Varianten, auf eigenes Risiko: Kennung des
        # Panels nicht pruefen. Standard: Passt sie nicht, gibt es keinen Bildaufbau.
        cv.Optional(CONF_SKIP_ID_CHECK, default=False): cv.boolean,
        cv.Optional(CONF_ON_REFRESH_DONE): automation.validate_automation(
            {
                cv.GenerateID(CONF_TRIGGER_ID): cv.declare_id(RefreshDoneTrigger),
            }
        ),
    }
)

MODEL_SCHEMAS = {
    # EL020L8C4C, Schwarz/Weiss/Gelb/Rot, 200 x 152
    "2.0in": BASE_SCHEMA.extend({cv.GenerateID(): cv.declare_id(SolumEpaper20)}),
    # EL029D3WRA, Schwarz/Weiss/Rot, 384 x 168
    "2.9in": BASE_SCHEMA.extend({cv.GenerateID(): cv.declare_id(SolumEpaper29)}),
    # ELM35R8C4C, Schwarz/Weiss/Gelb/Rot, 480 x 224
    "3.5in": BASE_SCHEMA.extend({cv.GenerateID(): cv.declare_id(SolumEpaper35)}),
}

CONFIG_SCHEMA = cv.All(
    cv.typed_schema(MODEL_SCHEMAS, key=CONF_MODEL, lower=True),
    cv.has_at_most_one_key(CONF_PAGES, CONF_LAMBDA),
)


def _final_validate(config):
    # Wie epaper_spi: Zeichnet LVGL (oder ein anderer externer Schreiber) ins
    # Display, kein Testbild und standardmaessig kein eigener Takt. Ohne
    # lambda/pages und ohne LVGL ein Testbild zeigen.
    if CONF_LAMBDA not in config and CONF_PAGES not in config:
        if display.has_external_writer(config[CONF_ID]):
            config.setdefault(CONF_UPDATE_INTERVAL, cv.update_interval("never"))
        else:
            config[CONF_SHOW_TEST_CARD] = True
    config.setdefault(CONF_UPDATE_INTERVAL, cv.update_interval("15min"))
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await display.register_display(var, config)

    cg.add(var.set_clk_pin(await cg.gpio_pin_expression(config[CONF_CLK_PIN])))
    cg.add(var.set_mosi_pin(await cg.gpio_pin_expression(config[CONF_MOSI_PIN])))
    cg.add(var.set_cs_pin(await cg.gpio_pin_expression(config[CONF_CS_PIN])))
    cg.add(var.set_dc_pin(await cg.gpio_pin_expression(config[CONF_DC_PIN])))
    cg.add(var.set_reset_pin(await cg.gpio_pin_expression(config[CONF_RESET_PIN])))
    cg.add(var.set_busy_pin(await cg.gpio_pin_expression(config[CONF_BUSY_PIN])))
    if config[CONF_SKIP_ID_CHECK]:
        cg.add(var.set_skip_id_check(True))

    if CONF_LAMBDA in config:
        lambda_ = await cg.process_lambda(
            config[CONF_LAMBDA], [(display.DisplayRef, "it")], return_type=cg.void
        )
        cg.add(var.set_writer(lambda_))

    for conf in config.get(CONF_ON_REFRESH_DONE, []):
        trigger = cg.new_Pvariable(conf[CONF_TRIGGER_ID], var)
        await automation.build_automation(trigger, [(cg.bool_, "ok")], conf)
