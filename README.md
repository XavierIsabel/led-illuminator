# Can a light source hold itself steady?

`led-illuminator`

![3D render of the board, with the USB-C input on the left, the LED driver in the middle, the ESP32 module on the right and the light-sensor tab at the bottom](docs/board-3d.png)

A light source built to drive anything you can drive with a current, such as an LED or a laser diode. The emitter connects by two wires. A buck driver holds its current, a DAC sets that current in software, and a light sensor facing the emitter closes a loop that keeps the output steady. The brightness is controlled by an analog voltage, so no PWM frequency reaches the light.

## What is in it

- **One constant-current output.** An MP24833 buck driver runs from a 12 V rail and senses the current on a 200 mΩ resistor. The emitter plugs into a 2-pin JST PH connector (J2).
- **USB-C power.** A CYPD3177 USB-PD sink controller asks the charger for 12 V. An AP63203 buck converter makes 3.3 V for the logic.
- **Current set by a DAC.** DAC2 biases the driver's feedback pin, so the ceiling current is a number in firmware instead of a resistor value.
- **Analog dimming.** DAC1 drives the driver's EN/DIM pin with a DC voltage.
- **A brightness loop.** A TEMT6000X01 light sensor on a snap-off tab feeds a fixed-point PI loop at 20 Hz.
- **A thermal guard.** An NTC thermistor throttles the output from 70 °C and cuts it at 85 °C, with a latched fault.
- **A motion sensor.** An LSM6DSO accelerometer and gyroscope at 104 Hz, to see when the device moves and what motion does to the light.
- **Bluetooth control.** Telemetry and commands over the Nordic UART Service, with settings saved in flash. A CP2102N USB serial port with automatic reset is used for flashing.

<table>
<tr>
<td width="50%"><img src="docs/board-top.png" alt="Top of the board"></td>
<td width="50%"><img src="docs/board-bottom.png" alt="Bottom of the board"></td>
</tr>
<tr>
<td>Top. Power and the LED driver on the left, the ESP32 module on the right. The thermistor (TH2) sits next to the module. The light sensor (Q3) is on the tab at the bottom.</td>
<td>Bottom. The USB-PD controller (U7), the USB serial bridge (U2), the IMU (U4) and the two reset transistors (Q1, Q2).</td>
</tr>
</table>

The board is 60 × 40 mm plus an 8 × 8.6 mm sensor tab, on two copper layers. Its silkscreen reads "Light Source V1", dated 2025/12/19.

## The current is set by a voltage, not by a part

The usual way to set the current of an MP24833 is the value of its sense resistor. Here a second path feeds the feedback pin. DAC2 (GPIO26) drives FB through R36, and FB sees the sense node through R30.

```
DAC2 ──R36 20 kΩ── FB ──R30 2 kΩ── LED− ──R7 0.2 Ω── GND
```

The driver regulates FB to V_FB = 0.2 V (datasheet, 0.19 to 0.21 V). The FB pin draws at most 100 nA, so the same current flows through R36 and R30. With V_S the voltage on the sense resistor

```
(V_DAC2 − V_FB) / R36 = (V_FB − V_S) / R30        same current in both resistors
V_S = V_FB · (1 + R30/R36) − V_DAC2 · R30/R36     solve for the sense voltage
I_LED = V_S / R7 = (0.22 − 0.1 · V_DAC2) / 0.2     put in the part values
I_LED = (2.2 − V_DAC2) / 2      [A]
```

Raising V_DAC2 pushes current into FB, so the driver needs less voltage on R7 to reach 0.2 V, and the emitter current drops. The ESP32 DAC is 8 bits over 0 to 3.3 V.

| DAC2 code | V_DAC2 | I_LED |
|---|---|---|
| 0 | 0 V | 1.1 A, the maximum |
| 155 (firmware default) | 2.0 V | about 100 mA |
| 170 and up | 2.2 V and up | 0 (off) |

R37 (10 kΩ) pulls the DAC2 line up to 3.3 V, so the output is off before the firmware runs. At boot the firmware writes code 255 first and then steps down to the saved value in 10 ms steps. It never steps from low current to high.

**The maximum current is 1.1 A** with these parts. It is reached with DAC2 at 0 V and the DIM input at full scale, and the FB tolerance gives 1.05 to 1.16 A. In general the ceiling is I_max = V_FB · (1 + R30/R36) / R7 = 0.22 V / R7. The MP24833 itself is rated for 3 A, its switch current limit is at least 3 A, and D5 is a 3 A diode. So reaching about 3 A needs R7 near 73 mΩ. A note on the schematic suggests stacking sense resistors, and two 200 mΩ resistors in parallel give 2.2 A. The emitter voltage must also stay below the 12 V input, because a buck driver only steps down. The overvoltage limit is set to 15 V by R28 and R29.

## Analog dimming, so no PWM reaches the light

Some uses must not see a PWM frequency in the light, and PWM dimming often brings thermal stability problems. So the brightness loop changes the current itself.

DAC1 (GPIO25) drives the EN/DIM pin with a DC voltage. The datasheet gives the analog range as 0.67 V (off) to 1.35 V (full current), with the current linear in between. With 3.3 V over 255 codes, that range spans DAC codes 52 to 104, so the loop has about 52 steps between off and full. R31 (10 kΩ) pulls DIM to ground, and the firmware keeps it at zero until the output is enabled.

PWM is possible in hardware but not used. The MP24833 accepts a 100 Hz to 2 kHz square wave on the same pin, above 1.5 V for plain PWM, or between 0.67 and 1.35 V to combine PWM with analog dimming and reach lower brightness. GPIO25 can also be driven by the ESP32's PWM peripheral. The firmware has no PWM code at the moment.

So the current has two layers. DAC2 sets the ceiling. DAC1 moves within it, 20 times a second, to hold the light constant.

## The brightness loop

In use the board sits in an enclosure where the light sensor faces the emitter it measures. The TEMT6000X01 phototransistor is on a small tab joined to the board by a row of eleven 0.5 mm holes, so it can be snapped off and placed in front of the emitter. Its current flows into R11 (10 kΩ), and the voltage goes to GPIO39 (ADC1 channel 3) through header J4 on the tab and J3 on the board (3.3 V, signal, ground), wired together once the tab is off.

The firmware reads the sensor in millivolts at 20 Hz. A PI controller compares it with a setpoint (800 mV by default) and drives DAC1. It runs in Q16.16 fixed point (Kp = 0.02 and Ki = 0.05 by default), clamps its output to the DAC range and trims the integrator at the limits so it does not wind up. The integrator resets whenever the output is disabled, so the light does not jump on enable.

## The thermal guard

The thermistor (TH2, NCP18XH103F03RB, 10 kΩ at 25 °C, B = 3380 K) is on the main board next to the ESP32 module, under a 10 kΩ pull-up (R12) on GPIO36 (ADC1 channel 0). The emitter is wired off the board, so the thermistor reads the board's temperature, not the emitter's. The firmware converts it with the B-parameter equation once a second.

Below 70 °C the brightness command passes unchanged. From 70 °C to 85 °C it is scaled down in a straight line to zero. At 85 °C the output is cut and an overtemperature fault latches. It clears only once the board is below 65 °C and the host sends `FAULT CLR`. If the board is already at 85 °C at power-up, the output stays off.

## Motion

The LSM6DSO is on I²C at 0x6A (GPIO21 and GPIO22, 100 kHz), set to 104 Hz, ±2 g and ±250 dps. It is there to see when the device moves and what motion does to the light. The firmware keeps about 5 s of samples in a ring buffer and streams them over Bluetooth next to the light and temperature readings.

## Bluetooth

The board advertises as `LED-SRC` with the Nordic UART Service. It sends a summary line at 10 Hz (temperature, light reading, both DAC codes, throttle and faults) and IMU lines at 104 Hz. Text commands set the light setpoint, the DAC2 bias, the thermal limits and the PI gains, and handle enable, save and fault clear. On a fresh board the output starts disabled, so send `ENABLE 1` and then `SAVE`. The full protocol is in [firmware/README.md](firmware/README.md).

## Build and flash

The firmware needs ESP-IDF v5.3 LTS. The committed `sdkconfig` was generated with 5.3.5.

```bash
git clone https://github.com/XavierIsabel/led-illuminator
cd led-illuminator/firmware
. $IDF_PATH/export.sh
idf.py set-target esp32
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

The hardware opens in KiCad 9 or later from `hardware/led-source.kicad_pro`. `hardware/production/` holds the files sent to PCBWay on 2026-01-09 (Gerbers and drill files, BOM, pick-and-place positions, IPC netlist). Their copper and outline match the current board file.

## Status

Boards were manufactured. They have not been tested yet, and nothing has been measured, so there are no figures here for stability, drift or current accuracy. The firmware has not yet run on a board. The image at the top is a KiCad render, not a photo.

The firmware was built in 2026 with AI coding agents.

The 3D models in the renders come from the KiCad library, matched pad for pad to each footprint. Two parts have no official model. The 47 µH inductor (L4) is shown with a similar Bourns model in the renders only, and the light sensor has none.

## Structure

```
hardware/
├── led-source.kicad_pro, .kicad_sch, .kicad_pcb
├── custom_symbols.kicad_sym     symbols for the parts not in the KiCad library
├── custom_footprints.pretty/    footprints for those parts
├── 3d/                          ESP32 module model
├── led-source.step              3D model of the assembled board
├── documentation/datasheets.md  links to the manufacturers' datasheets
├── production/                  Gerbers, drill, BOM, positions, netlist
├── LICENSE                      CERN-OHL-P-2.0
└── NOTICE
firmware/
├── main/
│   ├── drv/                     ADC, DAC, I²C, LSM6DSO, thermistor
│   ├── app/                     brightness loop, thermal guard, IMU, shared state
│   ├── ble/                     NimBLE UART service and command parser
│   ├── util/                    settings in flash, ring buffer
│   ├── app_cfg.h                pin map and defaults
│   └── main.c                   boot sequence
├── sdkconfig.defaults, sdkconfig, partitions.csv
├── README.md                    pins, Bluetooth protocol, safety notes
└── LICENSE                      MIT
docs/                            renders and the schematic (PDF and PNG)
```

The full schematic is in [docs/schematic.pdf](docs/schematic.pdf).

![Schematic](docs/schematic.png)

## License

Firmware MIT, see [firmware/LICENSE](firmware/LICENSE). Hardware CERN-OHL-P-2.0, see [hardware/LICENSE](hardware/LICENSE). Copyright (c) 2025–2026 Xavier Isabel. Third-party footprints, symbols and the ESP32 model keep their own terms, see [hardware/NOTICE](hardware/NOTICE).
