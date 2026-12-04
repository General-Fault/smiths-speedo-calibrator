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

| Teensy pin | Connects to |
|---|---|
| 2 | Driver EN (active low) |
| 3 | Driver STEP (must be a PWM pin) |
| 4 | Driver DIR |
| 5 | MODE button → GND |
| 6 | UP button → GND |
| 7 | DOWN button → GND |
| 8 | START/STOP button → GND |
| 9 | Speed sensor output (optional) |
| 14 / 15 / 16 | Driver MS1 / MS2 / MS3 (MS3 is A4988 only) |
| 17 | TMC2209 SPREAD (standalone mode only) |
| 18 / 19 | OLED SDA / SCL |
| 0 / 1 | TMC2209 UART (UART mode only): TX → 1 kΩ → PDN_UART, RX → PDN_UART |
| 3.3V | Driver logic VDD/VIO, sensor, OLED (or power the OLED from 5 V) |
| GND | All grounds, **including the 24 V supply ground** |

### A4988 notes
- Link **RESET to SLEEP** or the outputs never turn on.
- Current limit: `I_trip = VREF / (8 × R_sense)`. For the 0.8 A motor aim for ~0.7 A:
  R050 → 0.28 V, R068 → 0.38 V, R100 → 0.56 V.

### TMC2209 notes
- **Remove the RESET–SLEEP link** before fitting a TMC2209 in the same socket.
- Pin positions vary by brand; wire by the printed labels.
- Standalone: set ~0.55–0.6 A RMS with the VREF pot (formula depends on the module).
- UART: current comes from `TMC_RMS_MA` in `config.h`; some modules need a solder jumper to route UART to PDN_UART.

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
