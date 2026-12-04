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

#define DRIVER_TYPE DRIVER_A4988   // <-- change this when the TMC2209 arrives

// ---------------- Pins (Teensy 3.2) ----------------
// STEP must be a PWM pin. On Teensy 3.2 pin 2 is NOT PWM, so STEP moved to pin 3.
// PWM pins on Teensy 3.2: 3 4 5 6 9 10 20 21 22 23 25 32
const int PIN_EN     = 2;    // driver EN (active LOW). -1 if EN is hard-wired low.
const int PIN_STEP   = 3;
const int PIN_DIR    = 4;    // pin 4 shares pin 3's PWM timer, but as a plain digital output that's fine

// Microstep select pins. -1 = hard-wired on the module (then MICROSTEPS must match the wiring).
const int PIN_MS1    = 14;
const int PIN_MS2    = 15;
const int PIN_MS3    = 16;   // A4988 only (TMC2209 has no MS3)
const int PIN_SPREAD = 17;   // TMC2209 standalone only: HIGH = SpreadCycle. -1 if not wired.

// Buttons: each between its pin and GND (internal pull-ups)
const int PIN_MODE   = 5;
const int PIN_UP     = 6;
const int PIN_DOWN   = 7;
const int PIN_RUN    = 8;    // START / STOP
const int PIN_SENSOR = 9;    // once-per-rev sensor on the output shaft. -1 if not fitted.
// I2C display: SDA = 18, SCL = 19 (Teensy 3.2 and 4.x default Wire pins)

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
const int   TPM_MIN = 100, TPM_MAX = 5000;

// ---------------- TMC2209 options ----------------
// Switch from StealthChop (quiet) to SpreadCycle (more torque at speed) above this MOTOR rpm.
// Set to 0 to stay in StealthChop. Applies to both TMC2209 modes.
const float TMC_SPREAD_ABOVE_MOTOR_RPM = 250.0f;   // ~750 rpm at the gauge (~30 mph)

// UART mode only
#define TMC_SERIAL Serial1                // Teensy 3.2: RX1 = pin 0, TX1 = pin 1
const float    TMC_RSENSE   = 0.11f;      // sense resistor on the module (BTT/FYSETC modules: 0.11 ohm)
const uint8_t  TMC_ADDRESS  = 0;          // set by MS1/MS2 on the module in UART mode (both low = 0)
const uint16_t TMC_RMS_MA   = 580;        // ~72% of the 0.8 A motor rating

// ---------------- Derived ----------------
const float MAX_OUTPUT_RPM = MAX_MOTOR_RPM * OUTPUT_PER_MOTOR;
const float TMC_SPREAD_ABOVE_HZ = TMC_SPREAD_ABOVE_MOTOR_RPM / 60.0f * FULL_STEPS_PER_REV * MICROSTEPS;
