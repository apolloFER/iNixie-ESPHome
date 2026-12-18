"""
I2C probe component: scans the bus and dumps candidate device registers.

Useful for identifying what is populated on a board (e.g. an accelerometer)
before configuring drivers. Publishes a single-line report and logs every
address found.

Recognised devices on the iNixie clock:
  0x19  LIS3DH accelerometer (WHO_AM_I reg 0x0F == 0x33)
  0x32  RX8025T RTC (7-byte BCD time at reg 0x00)
  0x38  AHT20 temperature/humidity (status byte)
"""
import esphome.codegen as cg
from esphome.components import i2c, text_sensor
from esphome.components.i2c import I2CBus
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_I2C_ID
from esphome.types import ConfigType

DEPENDENCIES = ["i2c"]
AUTO_LOAD = ["text_sensor"]

DOMAIN = "i2c_probe"
CONF_REPORT = "report"
CONF_SCAN_ON_BOOT = "scan_on_boot"

i2c_probe_ns = cg.esphome_ns.namespace("i2c_probe")
I2CProbeComponent = i2c_probe_ns.class_("I2CProbeComponent", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(I2CProbeComponent),
        cv.GenerateID(CONF_I2C_ID): cv.use_id(I2CBus),
        cv.Optional(CONF_SCAN_ON_BOOT, default=True): cv.boolean,
        cv.Optional(CONF_REPORT): text_sensor.text_sensor_schema(),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config: ConfigType) -> None:
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await cg.add_variable(var.set_i2c_bus, config[CONF_I2C_ID])
    cg.add(var.set_scan_on_boot(config[CONF_SCAN_ON_BOOT]))

    if report_conf := config.get(CONF_REPORT):
        sens = await text_sensor.new_text_sensor(report_conf)
        cg.add(var.set_report_sensor(sens))
