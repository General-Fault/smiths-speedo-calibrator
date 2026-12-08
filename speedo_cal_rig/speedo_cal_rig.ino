/*
  Smiths magnetic speedometer calibration rig
  -------------------------------------------
  Teensy 3.2 (also builds on 4.x) + stepper driver + SSD1306 128x64 I2C OLED
  + 3 buttons + optional once-per-rev speed sensor on the output shaft.

  All hardware settings are in config.h. To switch from the A4988 to the
  TMC2209, change DRIVER_TYPE there (and MICROSTEPS / pins if needed).

  Buttons
    RUN               : START / STOP (ramps up / down)
    MODE              : select field   MPH -> RPM -> TPM -> MPH ...
    UP / DOWN         : adjust the selected field
                        tap = 1 step, hold = auto-repeat, hold > 2.5 s = 10x steps
      MPH field : 1 mph steps   (gauge rpm = mph * TPM / 60)
      RPM field : 10 rpm steps  (gauge input-shaft rpm)
      TPM field : 1 TPM steps   (keeps whichever of MPH/RPM you set last constant)

  Libraries: Adafruit_SSD1306, Adafruit_GFX. TMCStepper only for DRIVER_TMC2209_UART.
*/

#include <Wire.h>
#include <EEPROM.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#include "config.h"
#include "StepperDriver.h"
#include "A4988Driver.h"
#include "TMC2209Driver.h"
#include "Button.h"

// ---------------- Driver instance ----------------
#if DRIVER_TYPE == DRIVER_A4988
A4988Driver stepper(PIN_STEP, PIN_DIR, PIN_EN, PIN_MS1, PIN_MS2, PIN_MS3,
                    PIN_RESET, PIN_SLEEP, MICROSTEPS);
#elif DRIVER_TYPE == DRIVER_TMC2209
TMC2209Driver stepper(PIN_STEP, PIN_DIR, PIN_EN, PIN_MS1, PIN_MS2, PIN_SPREAD, PIN_CLK,
                      MICROSTEPS, TMC_SPREAD_ABOVE_HZ);
#elif DRIVER_TYPE == DRIVER_TMC2209_UART
TMC2209UartDriver stepper(PIN_STEP, PIN_DIR, PIN_EN, PIN_CLK, TMC_SERIAL, TMC_RSENSE, TMC_ADDRESS,
                          TMC_RMS_MA, MICROSTEPS, TMC_SPREAD_ABOVE_HZ);
#else
#error "Unknown DRIVER_TYPE in config.h"
#endif

StepperDriver &drv = stepper;

// ---------------- CPU cycle counter (for the speed sensor) ----------------
#if defined(__IMXRT1062__)
  #define CPU_HZ F_CPU_ACTUAL
#else
  #define CPU_HZ F_CPU
#endif

// ---------------- State ----------------
Adafruit_SSD1306 display(128, 64, &Wire, -1);
bool haveDisplay = false;

enum Field { F_MPH, F_RPM, F_TPM };
Field field     = F_MPH;
bool  running   = false;
bool  mphLocked = true;     // when TPM changes, hold MPH (true) or RPM (false) constant

int   tpm        = 1472;
float targetRpm  = 0.0f;    // gauge input-shaft setpoint
float currentRpm = 0.0f;    // ramped value actually being generated
float stepHz     = 0.0f;
float measuredRpm = NAN;    // NAN = no sensor / no reading yet

// ---------------- Settings in EEPROM ----------------
struct Settings { uint32_t magic; int32_t tpm; float targetRpm; };
const uint32_t SETTINGS_MAGIC = 0x53504431;   // "SPD1"
uint32_t saveDueAt = 0;

void loadSettings() {
  Settings s;
  EEPROM.get(0, s);
  if (s.magic == SETTINGS_MAGIC && s.tpm >= TPM_MIN && s.tpm <= TPM_MAX &&
      s.targetRpm >= 0 && s.targetRpm <= MAX_OUTPUT_RPM) {
    tpm = s.tpm;
    targetRpm = s.targetRpm;
  }
}

void scheduleSave() { saveDueAt = millis() + 3000; if (saveDueAt == 0) saveDueAt = 1; }

void serviceSave() {
  if (saveDueAt && (int32_t)(millis() - saveDueAt) >= 0) {
    Settings s = { SETTINGS_MAGIC, tpm, targetRpm };
    EEPROM.put(0, s);
    saveDueAt = 0;
  }
}

// ---------------- Conversions ----------------
float rpmToMph(float rpm) { return rpm * 60.0f / tpm; }
float mphToRpm(float mph) { return mph * tpm / 60.0f; }

float outputRpmToStepHz(float outRpm) {
  return outRpm / OUTPUT_PER_MOTOR / 60.0f * FULL_STEPS_PER_REV * drv.microsteps();
}

// ---------------- Ramp ----------------
void updateRamp() {
  static uint32_t last = micros();
  static bool driverOn = false;
  static uint32_t enabledAtMs = 0;

  uint32_t now = micros();
  float dt = (now - last) * 1e-6f;
  if (dt < 0.005f) return;          // update at most every 5 ms
  last = now;

  // Driver enable: on while running or still ramping down, off when fully stopped (motor stays cool).
  bool wantOn = running || currentRpm > 0;
  if (wantOn && !driverOn) { drv.enable(true); driverOn = true; enabledAtMs = millis(); }
  else if (!wantOn && driverOn) { drv.enable(false); driverOn = false; }

  // After enabling, hold at standstill briefly before the first step.
  bool settling = driverOn && currentRpm == 0 && (millis() - enabledAtMs) < ENABLE_SETTLE_MS;

  float goal = (running && !settling) ? targetRpm : 0.0f;
  float maxDelta = RAMP_RPM_PER_SEC * dt;
  float prev = currentRpm;
  if (currentRpm < goal)      currentRpm = min(currentRpm + maxDelta, goal);
  else if (currentRpm > goal) currentRpm = max(currentRpm - maxDelta, goal);

  if (currentRpm != prev) {
    stepHz = outputRpmToStepHz(currentRpm);
    drv.setStepRate(stepHz);
  }
}

// ---------------- Speed sensor ----------------
volatile uint32_t sensEdges = 0;
volatile uint32_t sensLastCyc = 0;
uint32_t sensorMinCycles = 0;       // debounce: ignore edges closer than 2 ms

void sensorISR() {
  uint32_t c = ARM_DWT_CYCCNT;
  if (c - sensLastCyc < sensorMinCycles) return;
  sensLastCyc = c;
  sensEdges++;
}

void updateMeasurement() {
  if (PIN_SENSOR < 0) return;
  static uint32_t lastCheck = 0, prevEdges = 0, prevCyc = 0, lastEdgeMs = 0;
  static bool havePrev = false;
  if (millis() - lastCheck < 1000) return;
  lastCheck = millis();

  noInterrupts();
  uint32_t e = sensEdges, c = sensLastCyc;
  interrupts();

  uint32_t de = e - prevEdges;
  if (de > 0) {
    if (havePrev) {
      double seconds = (double)(c - prevCyc) / (double)CPU_HZ;
      measuredRpm = (float)(de / SENSOR_PULSES_PER_REV * 60.0 / seconds);
    }
    prevEdges = e; prevCyc = c; havePrev = true; lastEdgeMs = millis();
  } else if (millis() - lastEdgeMs > 3000) {
    measuredRpm = 0.0f;
    havePrev = false;               // also guards against cycle-counter wrap
    prevEdges = e;
  }
}

// ---------------- Buttons ----------------
Button btnMode, btnUp, btnDown, btnRun;

void adjust(int dir, int mult) {
  switch (field) {
    case F_MPH: {
      float mph = roundf(rpmToMph(targetRpm)) + dir * mult;
      targetRpm = mphToRpm(max(mph, 0.0f));
      mphLocked = true;
      break;
    }
    case F_RPM:
      targetRpm = roundf(targetRpm / 10.0f) * 10.0f + dir * 10.0f * mult;
      mphLocked = false;
      break;
    case F_TPM: {
      float mph = rpmToMph(targetRpm);
      tpm = constrain(tpm + dir * mult, TPM_MIN, TPM_MAX);
      if (mphLocked) targetRpm = mphToRpm(mph);
      break;
    }
  }
  targetRpm = constrain(targetRpm, 0.0f, MAX_OUTPUT_RPM);
  scheduleSave();
}

void handleUpDown(Button &b, int dir) {
  if (b.pressedEdge) { adjust(dir, 1); return; }
  uint32_t held = b.heldMs();
  if (held > 500 && millis() - b.lastRepeat >= 100) {
    b.lastRepeat = millis();
    adjust(dir, held > 2500 ? 10 : 1);
  }
}

void handleButtons() {
  btnMode.update(); btnUp.update(); btnDown.update(); btnRun.update();

  if (btnRun.pressedEdge) {
    running = !running;
    if (!running) scheduleSave();
  }
  if (btnMode.pressedEdge) {
    field = (Field)((field + 1) % 3);
  }

  if (!(btnUp.state && btnDown.state)) {
    handleUpDown(btnUp, +1);
    handleUpDown(btnDown, -1);
  }
}

// ---------------- Display ----------------
// Layout for a two-colour 128x64 OLED: rows 0-15 yellow, rows 16-63 blue.
// Text size 1 = 8 px tall, size 2 = 16 px tall.
void drawDisplay() {
  if (!haveDisplay) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  // ---- Yellow band (y 0-15): run state, driver, live speed ----
  display.setCursor(0, 0);
  if (!running && currentRpm == 0)  display.print(F("STOPPED"));
  else if (!running)                display.print(F("STOPPING"));
  else if (currentRpm != targetRpm) display.print(F("RAMPING"));
  else                              display.print(F("AT SPEED"));
  display.setCursor(60, 0);
  display.print(drv.name());
  if (drv.status()[0]) { display.print(' '); display.print(drv.status()); }   // TMC: ST = StealthChop, SP = SpreadCycle

  display.setCursor(0, 8);
  display.print(F("Now "));
  display.print(currentRpm, 1);
  display.print(F(" rpm"));

  // ---- Blue band (y 16-63) ----
  // Big MPH setpoint: y 18-33
  display.setTextSize(2);
  display.setCursor(0, 18);
  display.print(field == F_MPH ? '>' : ' ');
  display.print(rpmToMph(targetRpm), 1);
  display.print(F("mph"));

  display.setTextSize(1);
  display.setCursor(0, 36);
  display.print(field == F_RPM ? '>' : ' ');
  display.print(F("Set  "));
  display.print(targetRpm, 1);
  display.print(F(" rpm"));

  display.setCursor(0, 46);
  display.print(field == F_TPM ? '>' : ' ');
  display.print(F("TPM  "));
  display.print(tpm);

  display.setCursor(0, 56);
  if (PIN_SENSOR < 0 || isnan(measuredRpm)) {
    display.print(F(" Meas  --"));
  } else {
    display.print(F(" Meas "));
    display.print(measuredRpm, 1);
    if (running && currentRpm == targetRpm && targetRpm > 0) {
      float err = (measuredRpm - targetRpm) / targetRpm * 100.0f;
      display.print(err >= 0 ? F(" +") : F(" "));
      display.print(err, 1);
      display.print('%');
    }
  }
  display.display();
}

void logSerial() {
  static uint32_t last = 0;
  if (millis() - last < 1000) return;
  last = millis();
  static const char *const fieldNames[] = { "MPH", "RPM", "TPM" };
  Serial.print(F("mode="));     Serial.print(fieldNames[field]);
  Serial.print(F(" run="));     Serial.print(running);
  Serial.print(F(" tpm="));     Serial.print(tpm);
  Serial.print(F(" target="));  Serial.print(targetRpm, 1);
  Serial.print(F(" rpm ("));    Serial.print(rpmToMph(targetRpm), 1);
  Serial.print(F(" mph) current=")); Serial.print(currentRpm, 1);
  Serial.print(F(" step="));    Serial.print(stepHz, 0);
  Serial.print(F(" Hz meas="));
  if (isnan(measuredRpm)) Serial.println(F("--")); else Serial.println(measuredRpm, 1);
}

// ---------------- Startup helpers ----------------
bool i2cPresent(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

uint8_t findDisplay() {
  Serial.print(F("I2C devices:"));
  for (uint8_t a = 1; a < 127; a++) {
    if (i2cPresent(a)) { Serial.print(F(" 0x")); Serial.print(a, HEX); }
  }
  Serial.println();
  const uint8_t candidates[] = { OLED_I2C_ADDR, 0x3C, 0x3D };
  for (uint8_t a : candidates) if (i2cPresent(a)) return a;
  return 0;
}

void haltWithMessage(const __FlashStringHelper *msg, bool haveDisplay) {
  Serial.println(msg);
  if (haveDisplay) {
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.print(msg);
    display.display();
  }
  while (true) { delay(100); }
}

// ---------------- Setup / loop ----------------
void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}   // give the serial monitor up to 3 s to connect
  Serial.println(F("Speedo calibration rig starting"));

#if !defined(__IMXRT1062__)
  // Teensy 3.x: make sure the DWT cycle counter is running
  ARM_DEMCR |= ARM_DEMCR_TRCENA;
  ARM_DWT_CTRL |= ARM_DWT_CTRL_CYCCNTENA;
#endif

  btnMode.begin(PIN_MODE);
  btnUp.begin(PIN_UP);
  btnDown.begin(PIN_DOWN);
  btnRun.begin(PIN_RUN);

  if (PIN_SENSOR >= 0) {
    sensorMinCycles = CPU_HZ / 500;   // 2 ms
    pinMode(PIN_SENSOR, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(PIN_SENSOR), sensorISR, FALLING);
  }

  loadSettings();

  Wire.begin();
  uint8_t addr = findDisplay();
  haveDisplay = addr && display.begin(SSD1306_SWITCHCAPVCC, addr);
  if (!haveDisplay) {
    Serial.println(F("No SSD1306 found (tried config address, 0x3C, 0x3D)"));
  } else {
    Serial.print(F("Display OK at 0x")); Serial.println(addr, HEX);
  }
  if (haveDisplay && addr != OLED_I2C_ADDR) {
    Serial.print(F("Display found at 0x")); Serial.print(addr, HEX);
    Serial.println(F(" - update OLED_I2C_ADDR in config.h"));
  }

  if (!drv.begin()) {
    haltWithMessage(F("Stepper driver config failed (check MICROSTEPS / UART wiring)"), haveDisplay);
  }
  drv.setDirection(REVERSE_DIRECTION);
  Serial.print(F("Driver: ")); Serial.print(drv.name());
  Serial.print(F("  microsteps: ")); Serial.println(drv.microsteps());

  if (haveDisplay) drawDisplay();
}

void loop() {
  handleButtons();
  updateRamp();
  updateMeasurement();
  serviceSave();
  logSerial();

  static uint32_t lastDraw = 0;           // ~25 ms per refresh at 400 kHz I2C
  if (millis() - lastDraw >= 200) {
    lastDraw = millis();
    drawDisplay();
  }
}
