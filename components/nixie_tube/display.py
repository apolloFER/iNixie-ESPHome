"""
ESPHome display platform for the 6-tube iNixie clock (ESP32-C3).

The nixie cathodes are driven by 8 x 74HC595-class shift registers in series
(64 bits) fed over SPI:
  - SPI mode 0, MSB-first (use the `spi:` bus in YAML)
  - Latch: manual GPIO, low -> 8-byte transfer -> high
  - 6 tubes x 10 digits map to 60 of the 64 bits; the two colon anodes sit on
    the remaining gap bits (20 and 42)
  - Frame packing and bit table are identical to the vendor firmware
"""
from esphome import pins
import esphome.codegen as cg
from esphome.components import display, spi
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.types import ConfigType

DEPENDENCIES = ["spi"]
AUTO_LOAD = ["display"]

CONF_LATCH_PIN = "latch_pin"

nixie_tube_ns = cg.esphome_ns.namespace("nixie_tube")
NixieTubeDisplay = nixie_tube_ns.class_(
    "NixieTubeDisplay", cg.PollingComponent, spi.SPIDevice
)
NixieTubeDisplayRef = NixieTubeDisplay.operator("ref")


CONFIG_SCHEMA = (
    display.BASIC_DISPLAY_SCHEMA.extend(
        {
            cv.GenerateID(): cv.declare_id(NixieTubeDisplay),
            cv.Required(CONF_LATCH_PIN): pins.gpio_output_pin_schema,
        }
    )
    .extend(spi.spi_device_schema(cs_pin_required=False))
)


async def to_code(config: ConfigType) -> None:
    var = cg.new_Pvariable(config[CONF_ID])
    await spi.register_spi_device(var, config, write_only=True)
    await display.register_display(var, config)

    await cg.add_pin(var.set_latch_pin, config[CONF_LATCH_PIN])

    await display.add_writer(var, config, NixieTubeDisplayRef)
