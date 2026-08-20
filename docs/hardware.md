# Hardware

Everything here is taken from the firmware that actually runs the machine —
[`esp32_controller.ino`](../firmware/esp32_controller/esp32_controller.ino) and
[`mega_driver.ino`](../firmware/mega_driver/mega_driver.ino). If you change a
pin in one place, change it in the other.

![The electronics bay](images/electronics-bay.jpg)

*Reservoirs and ultrasonic sensors up top, tubing down to the pump bank, and
the driver stack, Mega, ESP32 and 12 V supply on the lower shelf.*

## Bill of materials

| Part | Qty | Notes |
|---|---|---|
| ESP32 WROOM-32 (38-pin) | 1 | WiFi AP, web server, color math, display driver |
| Arduino Mega 2560 | 1 | Chosen over an Uno purely for pin count — 5 drivers, 5 sensors, a mixer and two UARTs do not fit on an Uno |
| Nextion NX4832F035 | 1 | 3.5", 320×480, resistive touch |
| NEMA 17 stepper, 6-wire | 5 | Only 4 wires used, center taps left unconnected |
| TB6600 stepper driver | 1 | |
| YS DIV268N stepper driver (5 A) | 4 | |
| 60 ml syringe | 5 | In 3D-printed lead-screw frames |
| Mechanical check valve | 10 | Two per pump — one on the intake, one on the output |
| T / Y junction | 5 | Switches each pump between fill and dispense; no solenoids needed |
| L298N motor driver | 1 | Mixer motor |
| DC gear motor | 1 | Mixer |
| HC-SR04 ultrasonic sensor | 5 | Tank level, one per reservoir |
| 12 V 5 A switching PSU | 1 | See the power note below |
| Buck converter | 1 | 12 V → 5 V for the ESP32 and Nextion |

### Coil pairing on the 6-wire steppers

Measured at 2.5 Ω per coil:

- **Coil A** — Black + Green
- **Coil B** — Blue + Red

Wired into the drivers as `A+ = Black`, `A- = Green`, `B+ = Blue`, `B- = Red`.

## Pin assignments

### ESP32

| Function | GPIO | Direction |
|---|---|---|
| Nextion RX2 | 16 | from Nextion TX |
| Nextion TX2 | 17 | to Nextion RX |
| Mega UART RX1 | 14 | from Mega TX — **through a voltage divider** |
| Mega UART TX1 | 27 | to Mega RX, direct |
| Power | VIN 5 V | from the buck converter |

Serial ports: USB `115200`, Mega `9600`, Nextion `9600`.

> **Never use GPIO9 or GPIO10.** They are wired to the internal flash. Using
> them for UART produces garbage data and random crashes.

### Arduino Mega

| Function | Pins |
|---|---|
| ESP32 UART RX1 | 19 (from ESP32 TX, direct) |
| ESP32 UART TX1 | 18 (to ESP32 RX, through divider) |
| Pump C — Cyan | PUL = 3, DIR = 4 |
| Pump M — Magenta | PUL = 5, DIR = 6 |
| Pump Y — Yellow | PUL = 7, DIR = 8 |
| Pump K — Black | PUL = 9, DIR = 10 |
| Pump W — White | PUL = 11, DIR = 12 |
| Mixer (L298N) | IN1 = 24, IN2 = 26, ENA = 44 |
| Tank sensor C | TRIG = 30, ECHO = 31 |
| Tank sensor M | TRIG = 32, ECHO = 33 |
| Tank sensor Y | TRIG = 34, ECHO = 35 |
| Tank sensor K | TRIG = 36, ECHO = 37 |
| Tank sensor W | TRIG = 38, ECHO = 39 |

Pins 9 and 10 are fine here — the flash-pin warning is ESP32-only.

`ENA` on the TB6600 and DIV268N drivers is left **unconnected** (they enable
themselves). `PUL-` and `DIR-` go to ground.

The bench-test sketches in [`firmware/tests/`](../firmware/tests/) use their own
pin numbers and were never updated to match the final wiring — for example
[`pwm_dc.ino`](../firmware/tests/pwm_dc/pwm_dc.ino) drives the mixer on
`22/24/44`, and [`test_ultra_sonic.ino`](../firmware/tests/test_ultra_sonic/test_ultra_sonic.ino)
reads a single sensor on `52/53`. Treat this file as authoritative.

## Logic level shifting

The ESP32 is a 3.3 V part and the Mega drives 5 V. One direction needs
attention:

```
Mega TX (5V) ──[ 4.7k ]──┬── ESP32 RX (GPIO14)
      Yellow-Purple-Red  │
                      [ 10k ]  Brown-Black-Orange
                         │
                        GND
```

That divides 5 V down to about 3.4 V, which is safe. The other direction —
ESP32 TX at 3.3 V into Mega RX — needs nothing, because 3.3 V already clears
the Mega's logic-high threshold.

## Power

- Use the **12 V 5 A** supply. A 3 A supply browns out when several steppers
  move at once.
- A buck converter drops 12 V to 5 V for the ESP32 and the Nextion.
- **Do not use an MB102 breadboard supply.** It tops out around 700 mA, which
  is nowhere near enough, and it was removed from this build.
- **Common ground is mandatory** across the PSU, both controllers, all five
  drivers and the L298N. UART between two boards that do not share a ground
  produces intermittent garbage that looks like a software bug.

## Tank level sensing

Each ultrasonic sensor sits in the lid of a reservoir and measures the air gap
down to the liquid surface. Two constants per tank convert that distance to a
percentage, in `mega_driver.ino`:

```cpp
float FULL_CM[NUM_PUMPS]  = { 9.0, 9.0, 9.0, 9.0, 9.0 };
float EMPTY_CM[NUM_PUMPS] = {12.5,12.5,12.5,12.5,12.5};
```

`9.0 cm` is the distance to a full tank, `12.5 cm` the distance to an empty
one, so the usable span is only **3.5 cm**. Measure your own containers and
edit these — the percentage is meaningless otherwise. A reading of `-1`
(no echo within the 30 ms timeout) is reported as 0%.

## Pump mechanics

A stepper turns a lead screw, which pushes a 3D-printed carriage onto a 60 ml
syringe plunger. Two check valves and a T-junction per pump mean the same
linear motion both fills and dispenses, with no solenoids:

- **Plunger out** — the intake valve opens, the output valve stays shut, and
  the syringe draws paint from the reservoir.
- **Plunger in** — the intake valve shuts, the output valve opens, and paint
  goes to the mixing cup.

Volume comes from step counting at **223 steps/ml** — see
[calibration.md](calibration.md) for how that number was arrived at and why it
is tied to the exact paint consistency.

![The pump bank](images/pump-bank.jpg)

*Four of the five pumps. Note the flexible shaft couplers between each stepper
and its lead screw, and the inline check valves in the outflow tubing.*
