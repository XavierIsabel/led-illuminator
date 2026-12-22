# LED Illuminator

A stabilised LED light source on one small board. It runs from USB-C power, drives one LED with a constant-current buck driver, and keeps the light steady with a closed loop on an ambient light sensor. A thermistor guards the LED from overheating. An ESP32 runs the loops and streams telemetry over Bluetooth Low Energy.

It is my own project, from the schematic and layout to the firmware. The board is silkscreened "Light Source V1", dated 2025/12/19.

![3D render of the board](docs/board-3d.png)

> TODO(Xavier): one or two sentences on what you built it for and what it lights.

## Features

- **USB-C power.** A CYPD3177 USB-PD sink controller asks the charger for 12 V.
- **Constant-current LED driver.** An MP24833 buck converter from the 12 V rail, sensed on a 200 mΩ resistor, with 15 V output overvoltage protection.
- **Two DAC controls.** DAC1 drives the driver's analog dim input. DAC2 biases its feedback pin to set the nominal LED current in software.
- **Brightness loop.** A TEMT6000X01 light sensor feeds a fixed-point PI loop at 20 Hz that holds the measured light at a setpoint.
- **Thermal guard.** An NTC thermistor on the board throttles the LED from 70 °C and cuts it at 85 °C, with a latched fault.
- **Motion sensing.** An LSM6DSO accelerometer and gyroscope sampled at 104 Hz.
- **Bluetooth control.** Telemetry and commands over the Nordic UART Service. Settings are saved in flash.
- **USB serial port.** A CP2102N bridge with automatic reset for flashing.

> TODO(Xavier): measured performance (light stability over time, temperature drift, current range). None is recorded in the files.

| Top | Bottom |
|---|---|
| ![Top of the board](docs/board-top.png) | ![Bottom of the board](docs/board-bottom.png) |

## How it works

![Schematic](docs/schematic.png)

The full schematic is in [docs/schematic.pdf](docs/schematic.pdf).

### Power

Power comes in on a GCT USB4085 USB-C receptacle. An SMBJ15A TVS diode protects VBUS and two ESD9B5.0ST5G diodes protect the data lines. The CYPD3177 negotiates the supply. Two 5.1 kΩ resistors (R35, R3) set the requested voltage and current. The 12 V rail feeds the LED driver directly.

An AP63203WU buck converter with a 3.3 µH inductor makes the 3.3 V rail for the logic. A note on the schematic says it still works at 5 V if the 12 V request fails.

### LED driver

The MP24833-AGN-Z is a buck LED driver. It switches the 12 V rail through a 47 µH inductor (L4) and a 40 V 3 A Schottky diode (D5). The LED connects on a 2-pin JST PH connector (J2).

The driver regulates its FB pin to 0.2 V. The current sense resistor R7 is 200 mΩ, so on its own the LED current would be 1 A. A note on the schematic says the board is limited to 1 A for now and that stacked sense resistors would give 2 A. R28 (20 kΩ) and R29 (100 kΩ) set the overvoltage limit to 15 V.

> TODO(Xavier): which LED you use and its rated current. The firmware says to re-tune the bias once the LED is chosen.

### Brightness stabilisation

The TEMT6000X01 phototransistor sits on a small tab at the edge of the board, joined by a perforated edge. Its current flows into a 10 kΩ resistor (R11) and the voltage goes to GPIO39 (ADC1 channel 3). Headers J3 and J4 carry 3.3 V, the signal and ground across the tab.

The firmware reads the sensor in millivolts at 20 Hz. A PI controller compares it with a setpoint (800 mV by default) and drives DAC1 on GPIO25, which goes to the driver's EN/DIM pin. The loop runs in Q16.16 fixed point, clamps its output to the DAC range and trims the integrator at the limits so it does not wind up. The integrator resets whenever the output is disabled, so the light does not jump on enable.

> TODO(Xavier): where the light sensor sits in use (facing the LED, or measuring the lit scene).

### Temperature guard

A 10 kΩ NTC thermistor (NCP18XH103F03RB, B = 3380 K) sits under a 10 kΩ pull-up (R12) on GPIO36 (ADC1 channel 0). The firmware converts the voltage to a temperature with the B-parameter equation once per second.

Below 70 °C the brightness command passes through unchanged. Between 70 °C and 85 °C it is scaled down in a straight line to zero. At 85 °C the output is cut and an overtemperature fault latches. The fault clears only when the board has cooled below 65 °C and the host sends `FAULT CLR`. If the board is already at 85 °C at power-up, the output stays off.

> TODO(Xavier): where the LED is mounted relative to the board and the thermistor (the LED connects by wire on J2).

### Motion sensing

An LSM6DSOTR sits on I²C at address 0x6A (SDA GPIO21, SCL GPIO22, 100 kHz). The firmware sets it to 104 Hz, ±2 g and ±250 dps, keeps about 5 s of samples in a ring buffer, and streams them over Bluetooth.

> TODO(Xavier): what the IMU is for in this design.

### Microcontroller and communication

An ESP32-WROVER-E-N4R8 module (4 MB flash, 8 MB PSRAM) runs everything. An RC delay on EN (10 kΩ and 0.1 µF) holds it in reset until power is stable. A CP2102N bridges USB to UART0. Two SS8050 transistors turn its DTR and RTS lines into the EN and IO0 sequence, so the board can be flashed without buttons.

Over Bluetooth the board advertises as `LED-SRC` with the Nordic UART Service. It sends a summary line at 10 Hz (temperature, light reading, both DAC codes, throttle and faults) and IMU lines at 104 Hz. It accepts text commands for the setpoint, the bias, the thermal limits, the PI gains, enable, save and fault clear. The full protocol is in [firmware/README.md](firmware/README.md).

## Key design choices

### Setting the LED current from a DAC through the FB pin

The usual way to set the current of the MP24833 is the value of the sense resistor. Here a second path feeds the FB pin. DAC2 on GPIO26 drives FB through R36 (20 kΩ), and FB sees the sense node through R30 (2 kΩ).

```
DAC2 ──20 kΩ── FB ──2 kΩ── LED− ──0.2 Ω── GND
```

The driver holds FB at 0.2 V. Current from DAC2 into the FB node lifts it, so the driver needs less voltage on the sense resistor to reach 0.2 V, and it lowers the LED current. Working through the node gives

```
I_LED = (2.2 − V_DAC2) / 2      [A]
```

where V_DAC2 is the DAC2 output in volts. At 3.3 V the result is below zero, so the LED is off. The firmware default code 155 gives about 2.0 V, so about 100 mA. One DAC sets the operating current in software, with no change of parts.

The same circuit makes power-up safe. R37 (10 kΩ) pulls the DAC2 line up to 3.3 V, so the LED is off before the firmware runs. At boot the firmware writes DAC2 to code 255 first and then steps it down to the saved value in 10 ms steps. It never steps from low to high current.

### Analog dimming from a DAC

DAC1 on GPIO25 drives the EN/DIM pin as an analog voltage, so the brightness loop changes the LED current itself instead of chopping it. R31 (10 kΩ) pulls DIM to ground, and the firmware keeps it at zero until the output is enabled. A note on the schematic gives the analog range as 0.67 to 1.35 V and says PWM from 100 to 2000 Hz on the same pin also works. Both can be combined to reach lower brightness.

So the current has two layers. DAC2 sets the ceiling. DAC1 moves within it, 20 times a second, to hold the light constant.

> TODO(Xavier): why you chose analog dimming over PWM for the loop.

## Build and flash the firmware

The firmware needs ESP-IDF v5.3 LTS. The committed `sdkconfig` was generated with ESP-IDF 5.3.5.

```sh
cd firmware
. $IDF_PATH/export.sh
idf.py set-target esp32
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

On a fresh board the output starts disabled. Send `ENABLE 1` over Bluetooth to turn the LED on, then `SAVE` to keep the setting.

## Hardware files

Open `hardware/led-source.kicad_pro` in KiCad 9 or later. The board is 60 × 48.6 mm including the sensor tab, with two copper layers on a 1.6 mm board.

`hardware/production/` holds the files sent for fabrication and assembly (Gerbers and drill files in a zip, BOM, pick-and-place positions, IPC netlist). They were exported on 2026-01-09. Their copper and outline match the current board file.

Some vendor 3D models were not saved with the project. The renders in `docs/` use stock KiCad models in their place for the USB-C connector, the JST connector, the CP2102N, the IMU, the TVS diode, the transistors and the two inductors. The light sensor has no model.

> TODO(Xavier): whether boards were made and assembled, and whether the firmware was tested on them. A photo of a real board would replace the render at the top.

## Repository layout

```
led-illuminator/
├── hardware/
│   ├── led-source.kicad_pro / .kicad_sch / .kicad_pcb
│   ├── custom_symbols.kicad_sym      symbols for the non-library parts
│   ├── custom_footprints.pretty/     footprints for the non-library parts
│   ├── documentation/                datasheets for the main ICs
│   ├── led-source.step               3D model of the assembled board
│   ├── ESP32-WROVER-E-N4R8.step      3D model of the module
│   ├── production/                   Gerbers, drill, BOM, positions, netlist
│   ├── LICENSE                       CERN-OHL-P-2.0
│   └── NOTICE
├── firmware/
│   ├── main/
│   │   ├── drv/                      ADC, DAC, I²C, LSM6DSO, thermistor
│   │   ├── app/                      brightness loop, thermal guard, IMU, shared state
│   │   ├── ble/                      NimBLE UART service and command parser
│   │   ├── util/                     NVS settings, ring buffer
│   │   ├── app_cfg.h                 pin map and defaults
│   │   └── main.c                    boot sequence
│   ├── sdkconfig.defaults, sdkconfig, partitions.csv
│   ├── README.md                     pins, BLE protocol, safety notes
│   └── LICENSE                       MIT
└── docs/                             renders and schematic
```

## Licence

The firmware is under the [MIT licence](firmware/LICENSE). The hardware design is under the [CERN Open Hardware Licence v2, Permissive](hardware/LICENSE) (CERN-OHL-P-2.0). Copyright 2025–2026 Xavier Isabel.

The datasheets in `hardware/documentation/`, the ESP32 module 3D model and the vendor footprints and symbols keep their own terms. See [hardware/NOTICE](hardware/NOTICE).
