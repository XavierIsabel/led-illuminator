# Firmware

ESP-IDF firmware for the LED illuminator board (ESP32-WROVER-E, MP24833-AGN-Z
buck LED driver). See the [main README](../README.md) for the hardware.

## Hardware

| Function            | Pin / Channel                    |
|---------------------|----------------------------------|
| I²C (LSM6DSOTR)     | SDA=GPIO21, SCL=GPIO22 (100 kHz) |
| Thermistor (10 kΩ NTC, NCP18XH103F03RB) | GPIO36 / SENSOR_VP / ADC1_CH0 |
| Ambient light (TEMT6000X01)             | GPIO39 / SENSOR_VN / ADC1_CH3 |
| MP24833 DIM (analog)| GPIO25 / DAC1                    |
| MP24833 FB bias     | GPIO26 / DAC2                    |
| USB-UART (CP2102N)  | TXD0=GPIO1, RXD0=GPIO3           |
| LED supply          | 12 V via CYPD3177 USB-PD         |

### MP24833 FB network

```
DAC2 ──20kΩ── FB ──2kΩ── LED− ──0.2Ω── GND
```

MP24833 regulates V_FB = 0.2 V. Solving KCL:

```
I_LED = (2.2 − V_DAC2) / 2    [A]
```

Default `dac2_fb = 155` (≈ 2.0 V → **100 mA nominal**). Re-tune after the
LED is selected by updating the NVS key `dac2_fb` via the `SET FB <code>`
BLE command, then `SAVE`.

### Thermistor topology

```
3.3V ──10kΩ── SENSOR_VP ──NTC── GND
```

Voltage falls with rising temperature. Steinhart–Hart with R₀=10 kΩ @ 25 °C,
B=3380 K.

## Build & flash

Requires **ESP-IDF v5.3 LTS**.

```sh
. $IDF_PATH/export.sh
idf.py set-target esp32
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

## BLE

- Device name: `LED-SRC`
- Service: Nordic UART Service (NUS), UUID `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`
- Telemetry (TX → central):
  - `T,<ms>,<tC_x100>,<als_mv>,<dim>,<fb>,<thr_x100>,<flt>\n`  @ 10 Hz
  - `I,<ms>,<ax>,<ay>,<az>,<gx>,<gy>,<gz>\n`                  @ 104 Hz
- Commands (RX ← central, newline-terminated):

| Command           | Effect                                     |
|-------------------|--------------------------------------------|
| `SET BR <0-4095>` | brightness setpoint in mV (ALS reading)    |
| `SET FB <0-255>`  | DAC2 code (nominal I_LED)                  |
| `SET TWARN <C>`   | thermal warn threshold °C                  |
| `SET TMAX <C>`    | thermal cut threshold °C                   |
| `SET KP <float>`  | PI proportional gain                       |
| `SET KI <float>`  | PI integral gain                           |
| `SAVE`            | persist cfg to NVS                         |
| `GET CFG`         | dump all config values                     |
| `FAULT CLR`       | clear latched overtemp fault               |
| `ENABLE 0\|1`     | master enable of DIM output                |

## Safety

- Thermal throttle: brightness decays linearly between `T_warn` (70 °C) and
  `T_max` (85 °C). Above `T_max`, DIM is forced to 0 and a fault latches
  until both temperature falls below `T_warn − 5 °C` AND the host sends
  `FAULT CLR`.
- On boot, DAC2 is written to code 255 (LED off) before ramping to the
  configured bias — never the other direction.
- DIM stays at 0 until `cfg.enabled == 1` or the host sends `ENABLE 1`.
