#pragma once

#include <stdint.h>

/* Convert thermistor ADC voltage (mV) to °C using Steinhart–Hart with the
 * constants in app_cfg.h. Topology (a): voltage falls with rising T. */
float drv_therm_mv_to_celsius(uint32_t mv);
