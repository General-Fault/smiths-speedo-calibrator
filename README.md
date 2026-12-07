# Speedometer Calibration Rig

A bench rig for calibrating classic magnetic (eddy-current) speedometers, such as the Smiths SN 6142/00 fitted to the 1964–66 MG Midget Mk II / Austin-Healey Sprite Mk III.

A stepper motor spins the speedometer's input at an exact, crystal-controlled rpm. A Teensy generates the step pulses in hardware, so the speed holds steady even against the periodic drag of the odometer gears. You set the speed in mph (from the gauge's turns-per-mile figure) or directly in rpm, and an optional once-per-rev sensor shows the measured speed and its error.

## Features

- Set speed in **MPH**, **RPM**, or adjust **TPM** (turns per mile)
- Step pulses from a hardware PWM timer: exact rate, no jitter, no CPU load
- Smooth acceleration and deceleration ramps
- Optional speed sensor: shows measured rpm and % error, proving the motor isn't slipping
- Stepper driver abstraction: **A4988**, **TMC2209 standalone**, or **TMC2209 UART**, selected in `config.h`
- Settings (TPM and target speed) saved to EEPROM
- SSD1306 128×64 I2C OLED status display

## Hardware

| Part | Notes |
|---|---|
| Teensy 3.2 | Also builds on Teensy 4.x (but 4.x pins are not 5 V tolerant) |
| Stepper driver | A4988 now; TMC2209 recommended (smoother, quieter) |
| NEMA 17 stepper | Bohong 42HB34F08AB-06: 0.8 A, 6.2 Ω, 10 mH |
| GT2 belt drive, 3:1 step-up | 60T pulley (5 mm bore) on motor, 20T on output shaft, 158 mm closed belt, ~36.8 mm shaft spacing |
| Output shaft | 8 mm shaft in two 608 bearings, coupled to the gauge with a short length of speedo cable inner |
| 24 V supply | 2–3 A; 100 µF capacitor across the driver's motor supply pins |
| SSD1306 OLED | 0.96" 128×64, I2C. Board jumper "0x78" = address 0x3C |
| 4 pushbuttons | MODE, UP, DOWN, START/STOP |
| Speed sensor (optional) | Slotted optical or hall sensor, open-collector output, one pulse per output-shaft revolution |

## Wiring (Teensy 3.2)

The driver's logic header wires straight across to the Teensy's **left edge, pins 11 down to 4**, in order. Everything else is on the **right edge**.

### Driver (Teensy left edge)

| Teensy pin | A4988 module | TMC2209 module (BTT-style StepStick) |
|---|---|---|
| 11 | ENABLE | EN |
| 10 | MS1 | MS1 |
| 9 | MS2 | MS2 |
| 8 | MS3 | PDN/UART: Serial3 TX3 through a **1 kΩ resistor** (UART mode only) |
| 7 | RESET (firmware holds it high) | PDN/UART: Serial3 RX3 (UART mode only) |
| 6 | SLEEP (pulled up on the board; left undriven) | CLK (firmware holds it low = internal clock) |
| 5 | STEP | STEP |
| 4 | DIR | DIR |

Other driver pins: VDD/VIO → Teensy 3.3V, logic GND → Teensy GND, VMOT/VM → +24 V with a 100 µF capacitor to GND, motor coils to the four motor pins.

**Flash the firmware for the driver that's actually fitted** (`DRIVER_TYPE` in `config.h`). Pin 7 is driven high for the A4988 and pin 6 low for the TMC2209. The module's two PDN/UART pins are the same signal, so TX3 and RX3 can land on either.

### Controls and display (Teensy right edge)

| Teensy pin | Connects to |
|---|---|
| 23 | MODE button → GND |
| 22 | UP button → GND |
| 21 | DOWN button → GND |
| 20 | START/STOP button → GND |
| 19 | OLED SCL |
| 18 | OLED SDA |
| 17 | Speed sensor output (optional, open-collector) |
| 16 | Spare. Only used for SPREAD on a TMC2209 module that has the pin (set `PIN_SPREAD = 16`); the MusRock module doesn't |
| 3.3V | OLED VCC (or 5 V), sensor VCC, driver VDD/VIO |
| GND | All grounds, **including the 24 V supply ground** |

### A4988 notes
- No RESET–SLEEP jumper needed: the firmware holds RESET high, and SLEEP is pulled up on the board. If your board doesn't pull SLEEP up, set `PIN_SLEEP = 6`.
- Current limit: `I_trip = VREF / (8 × R_sense)`. For the 0.8 A motor aim for ~0.7 A:
  R050 → 0.28 V, R068 → 0.38 V, R100 → 0.56 V.

### TMC2209 notes
- Pin positions vary by brand; check the printed labels against the table above.
- Many modules (including the MusRock one) have no SPREAD pin, so standalone mode runs in StealthChop only. If it loses torque near top speed, use UART mode, which switches to SpreadCycle above `TMC_SPREAD_ABOVE_MOTOR_RPM` in software.
- Standalone: set ~0.55–0.6 A RMS with the VREF pot (formula depends on the module; ≈ VREF / 1.41 on BTT-style 0.11 Ω boards).
- UART: select `DRIVER_TMC2209_UART`; current comes from `TMC_RMS_MA`. Some modules need a solder jumper to route UART to the PDN pins.

### Motor
- Coil pairs read ~6.2 Ω; one pair to 1A/1B, the other to 2A/2B.
- Wrong direction? Swap the two wires of one coil, or set `REVERSE_DIRECTION = true`.
- **Never connect or disconnect the motor with the driver powered.**

## Building

1. Install the [Teensyduino](https://www.pjrc.com/teensy/td_download.html) board support in Arduino IDE 2.x.
2. Install libraries from the Library Manager: **Adafruit SSD1306** and **Adafruit GFX**. For `DRIVER_TMC2209_UART` also install **TMCStepper**.
3. Open `speedo_cal_rig/speedo_cal_rig.ino`.
4. Review `config.h`: driver type, pins, microsteps, gear ratio, motor speed limit.
5. Select board **Teensy 3.2 / 3.1**, then upload.

The serial monitor (115200 baud) lists the I2C devices found at startup and logs the target, commanded and measured speed once a second.

## Controls

| Button | Action |
|---|---|
| START/STOP | Toggle running (ramps up/down) |
| MODE | Select field: MPH → RPM → TPM |
| UP / DOWN | Adjust the selected field. Tap = 1 step, hold = repeat, hold > 2.5 s = 10× steps |

MPH steps are 1 mph, RPM steps 10 rpm, TPM steps 1. Changing TPM keeps whichever of MPH or RPM you set last constant.

## Configuration reference (`config.h`)

| Setting | Meaning |
|---|---|
| `DRIVER_TYPE` | `DRIVER_A4988`, `DRIVER_TMC2209`, or `DRIVER_TMC2209_UART` |
| `MICROSTEPS` | Must match the driver (A4988: 1–16, TMC2209: 8/16/32/64) |
| `OUTPUT_PER_MOTOR` | Output revs per motor rev (3.0 for the 60T→20T belt) |
| `MAX_MOTOR_RPM` | Set to ~75% of the speed where the motor stalls (see below) |
| `RAMP_RPM_PER_SEC` | Output-shaft acceleration |
| `TMC_SPREAD_ABOVE_MOTOR_RPM` | Switch TMC2209 to SpreadCycle above this motor speed (0 = never) |
| `OLED_I2C_ADDR` | 7-bit display address; the sketch also tries 0x3C / 0x3D |

## Calibration workflow

1. **Stall-margin test:** set the trip odometer to just before a rollover (e.g. 999.9), run at top speed, turn the driver current down until it skips, then set it to at least twice that.
2. **Check linearity:** run 20–70 mph and note the readings.
   - Same **percentage** error everywhere → adjust magnet strength.
   - Same **mph** error everywhere → needle position / zero preload.
   - Irregular, or up-vs-down readings differ → friction or hairspring problem.
3. **Adjust the magnet:** charge fully, then reduce in small steps with an AC demagnetizer, with the rig stopped and the magnet in a consistent orientation. Check at speed after each pass.
4. Aim for dead-on to 1–3% high, recheck after a day, then confirm in the car against GPS.

Speed reference at 1472 TPM: 30 mph = 736 rpm, 50 mph = 1227 rpm, 60 mph = 1472 rpm, 70 mph = 1717 rpm.

## Status

Syntax-checked for all three driver options; not yet tested on hardware.
