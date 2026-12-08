#pragma once
// =====================================================================
//  Speedometer calibration rig - hardware configuration
//  Target: Teensy 3.2 (also builds on Teensy 4.x; see pin notes below)
// =====================================================================

// ---------------- Stepper driver selection ----------------
#define DRIVER_A4988         1   // A4988 / DRV8825-style STEP/DIR module
#define DRIVER_TMC2209       2   // TMC2209 standalone: STEP/DIR + MS1/MS2/SPREAD pins, current set by VREF pot
#define DRIVER_TMC2209_UART  3   // TMC2209 over UART: current, microsteps and chopper mode set in software
                                 // (needs the TMCStepper library from the Library Manager)

#define DRIVER_TYPE DRIVER_TMC2209_UART   // generic purple TMC2209 over UART (needs the TMCStepper library)

// ---------------- Pins (Teensy 3.2) ----------------
// Driver header -> Teensy LEFT edge, pins 11..4, wired straight across in order.
// The StepStick header order (EN, MS1, MS2, MS3/PDN, RESET/PDN, SLEEP/CLK, STEP, DIR)
// lines up one-to-one with Teensy pins 11 down to 4 (easy breadboard wiring):
//
//   Teensy | A4988 module | TMC2209 module (BTT-style)
//   -------+--------------+---------------------------------------------
//     11   | ENABLE       | EN
//     10   | MS1          | MS1
//      9   | MS2          | MS2
//      8   | MS3          | PDN/UART  (Serial3 TX3 via 1k, UART mode only)
//      7   | RESET (high) | PDN/UART  (Serial3 RX3, UART mode only)
//      6   | SLEEP        | CLK (held LOW = internal clock)
//      5   | STEP         | STEP      (pin 5 is PWM-capable)
//      4   | DIR          | DIR
//
// Both PDN/UART pins on the module are the same signal, so TX3 (with its 1k resistor)
// and RX3 can land on either one.
// For the A4988 the firmware drives RESET high, so no RESET-SLEEP jumper is needed. SLEEP is
// pulled high on Pololu-style A4988 boards, so pin 6 is left undriven in A4988 mode: some
// TMC2209 modules ground CLK on the board, and driving pin 6 high into that would short it.
// For the TMC2209, pins 7/8 are left floating in standalone mode and become UART in UART mode.
// Flash firmware built for the driver that is actually fitted.
const int PIN_EN     = 11;   // driver EN (active LOW). -1 if EN is hard-wired low.
const int PIN_MS1    = 10;   // -1 = hard-wired on the module (then MICROSTEPS must match the wiring)
const int PIN_MS2    = 9;
const int PIN_MS3    = 8;    // A4988 only
const int PIN_RESET  = 7;    // A4988 only: held HIGH
const int PIN_SLEEP  = -1;   // A4988 only: set to 6 (held HIGH) only if your A4988 board does NOT pull SLEEP up
const int PIN_CLK    = 6;    // TMC2209 only: held LOW (internal clock). -1 to leave untouched.
const int PIN_STEP   = 5;    // must be a PWM pin (Teensy 3.2 PWM: 3 4 5 6 9 10 20 21 22 23 25 32)
const int PIN_DIR    = 4;

// Everything else -> Teensy RIGHT edge (pins 16..23)
const int PIN_SPREAD = -1;   // TMC2209 standalone only: HIGH = SpreadCycle. The MusRock module has no SPREAD pin,
                             // so standalone mode stays in StealthChop. Set to 16 for a module that has one.
const int PIN_SENSOR = -1;   // once-per-rev sensor on the output shaft: set to 17 once it is wired. -1 = not fitted.
// I2C display: SDA = 18, SCL = 19 (default Wire pins)
const int PIN_RUN    = 20;   // START / STOP   (buttons: each between its pin and GND, internal pull-ups)
const int PIN_DOWN   = 21;
const int PIN_UP     = 22;
const int PIN_MODE   = 23;

const bool REVERSE_DIRECTION = false;   // flip if the gauge input turns the wrong way

// ---------------- Display ----------------
const uint8_t OLED_I2C_ADDR = 0x3C;     // 7-bit address (board jumper "0x78" = 0x3C, "0x7A" = 0x3D)

// ---------------- Mechanics ----------------
const float FULL_STEPS_PER_REV    = 200.0f;  // 1.8 degree motor
const uint16_t MICROSTEPS         = 16;      // A4988: 1,2,4,8,16   TMC2209: 8,16,32,64
const float OUTPUT_PER_MOTOR      = 3.0f;    // 60T motor pulley -> 20T output pulley
const float SENSOR_PULSES_PER_REV = 1.0f;

// ---------------- Limits ----------------
const float MAX_MOTOR_RPM    = 700.0f;   // ~85 mph at 1472 TPM; refine with the stall test (use ~75% of stall speed)
const float RAMP_RPM_PER_SEC = 400.0f;   // output-shaft acceleration / deceleration
const uint32_t ENABLE_SETTLE_MS = 250;   // hold the motor energized at standstill this long before ramping
                                         // (lets the current settle and gives TMC2209 StealthChop its standstill tuning)
const int   TPM_MIN = 100, TPM_MAX = 5000;

// ---------------- TMC2209 options ----------------
// Switch from StealthChop (quiet) to SpreadCycle (more torque at speed) above this MOTOR rpm.
// Set to 0 to stay in StealthChop. Standalone mode needs PIN_SPREAD wired for this to do anything;
// UART mode switches over the UART instead.
const float TMC_SPREAD_ABOVE_MOTOR_RPM = 250.0f;   // ~750 rpm at the gauge (~30 mph)

// UART mode only
#if defined(__IMXRT1062__)
  #define TMC_SERIAL Serial2              // Teensy 4.x: RX2 = pin 7, TX2 = pin 8
#else
  #define TMC_SERIAL Serial3              // Teensy 3.2: RX3 = pin 7, TX3 = pin 8 (both land on the PDN pins)
#endif
const float    TMC_RSENSE   = 0.11f;      // sense resistor on the module (BTT/FYSETC modules: 0.11 ohm)
const uint8_t  TMC_ADDRESS  = 0;          // set by MS1/MS2 on the module in UART mode (both low = 0)
const uint16_t TMC_RMS_MA   = 580;        // ~72% of the 0.8 A motor rating

// ---------------- Derived ----------------
const float MAX_OUTPUT_RPM = MAX_MOTOR_RPM * OUTPUT_PER_MOTOR;
const float TMC_SPREAD_ABOVE_HZ = TMC_SPREAD_ABOVE_MOTOR_RPM / 60.0f * FULL_STEPS_PER_REV * MICROSTEPS;
