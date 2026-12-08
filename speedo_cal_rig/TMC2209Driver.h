#pragma once
#include "StepperDriver.h"
#include "config.h"

// ---------------------------------------------------------------------
//  TMC2209, standalone mode.
//  Microsteps from MS1/MS2, current from the VREF pot, chopper mode from
//  the SPREAD pin (LOW = StealthChop, HIGH = SpreadCycle).
//  CLK is held LOW so the chip uses its internal clock. PDN/UART is left alone.
//  Switches to SpreadCycle above spreadAboveHz (with 10% hysteresis).
// ---------------------------------------------------------------------
class TMC2209Driver : public StepDirDriver {
public:
  TMC2209Driver(int stepPin, int dirPin, int enPin, int ms1, int ms2, int spreadPin, int clkPin,
                uint16_t microsteps, float spreadAboveHz)
    : StepDirDriver(stepPin, dirPin, enPin, microsteps),
      ms1_(ms1), ms2_(ms2), spreadPin_(spreadPin), clkPin_(clkPin), spreadAboveHz_(spreadAboveHz) {}

  const char *name() const override { return "TMC2209"; }
  const char *status() const override { return spread_ ? "SP" : "ST"; }

protected:
  bool configure() override {
    bool m1, m2;
    switch (microsteps_) {          // TMC2209 standalone table: MS2 MS1
      case 8:  m1 = 0; m2 = 0; break;
      case 32: m1 = 1; m2 = 0; break;
      case 64: m1 = 0; m2 = 1; break;
      case 16: m1 = 1; m2 = 1; break;
      default: return false;
    }
    setPin(clkPin_, false);         // internal clock
    setPin(ms1_, m1);
    setPin(ms2_, m2);
    setSpread(false);
    return true;
  }

  // Standalone mode can only switch chopper mode if the SPREAD pin is wired.
  virtual bool canSwitchSpread() const { return spreadPin_ >= 0; }

  void onRateChange(float hz) override {
    if (spreadAboveHz_ <= 0 || !canSwitchSpread()) return;
    if (!spread_ && hz > spreadAboveHz_)             setSpread(true);
    else if (spread_ && hz < spreadAboveHz_ * 0.9f)  setSpread(false);
  }

  virtual void setSpread(bool on) {
    spread_ = on;
    setPin(spreadPin_, on);
  }

  int ms1_, ms2_, spreadPin_, clkPin_;
  float spreadAboveHz_;
  bool spread_ = false;
};

// ---------------------------------------------------------------------
//  TMC2209 over single-wire UART (TMCStepper library).
//  Current, microsteps and chopper mode are set in software; the VREF
//  pot and MS pins are ignored (MS1/MS2 become the UART address).
//  Wiring: TX -> 1k resistor -> PDN_UART;  RX -> PDN_UART directly.
//  With the default pins that's Teensy 8 (TX3) -> 1k -> PDN, Teensy 7 (RX3) -> PDN
//  (the module's two PDN/UART header pins are the same net).
// ---------------------------------------------------------------------
#if DRIVER_TYPE == DRIVER_TMC2209_UART
#include <TMCStepper.h>

class TMC2209UartDriver : public TMC2209Driver {
public:
  TMC2209UartDriver(int stepPin, int dirPin, int enPin, int clkPin, HardwareSerial &port, float rsense,
                    uint8_t address, uint16_t rmsMilliamps, uint16_t microsteps, float spreadAboveHz)
    : TMC2209Driver(stepPin, dirPin, enPin, -1, -1, -1, clkPin, microsteps, spreadAboveHz),
      port_(port), tmc_(&port, rsense, address), rmsMilliamps_(rmsMilliamps) {}

  const char *name() const override { return "TMC2209U"; }

protected:
  bool configure() override {
    setPin(clkPin_, false);          // internal clock
    port_.begin(115200);
    delay(10);
    tmc_.begin();
    // Retry for ~3 s: the chip's UART only works once VM (motor supply) is on.
    uint8_t result = 0xFF;
    for (int attempt = 0; attempt < 30; attempt++) {
      result = tmc_.test_connection();   // 0 = OK, 1 = no reply (line reads all 1s), 2 = line stuck low
      if (result == 0) break;
      delay(100);
    }
    Serial.print(F("TMC2209 UART test_connection: "));
    Serial.print(result);
    if (result == 0)      Serial.println(F(" (OK)"));
    else if (result == 1) Serial.println(F(" (no reply: VM off, UART jumper open, or TX/RX not on PDN)"));
    else if (result == 2) Serial.println(F(" (line stuck low: check wiring/short on PDN)"));
    else                  Serial.println();
    if (result != 0) return false;
    tmc_.pdn_disable(true);          // PDN_UART pin is used for UART
    tmc_.I_scale_analog(false);      // current from register, not VREF
    tmc_.mstep_reg_select(true);     // microsteps from register, not MS pins
    tmc_.toff(4);
    tmc_.blank_time(24);
    tmc_.rms_current(rmsMilliamps_);
    tmc_.microsteps(microsteps_);
    tmc_.pwm_autoscale(true);
    setSpread(false);
    return true;
  }

  bool canSwitchSpread() const override { return true; }   // switched over UART

  void setSpread(bool on) override {
    spread_ = on;
    tmc_.en_spreadCycle(on);
  }

private:
  HardwareSerial &port_;
  TMC2209Stepper tmc_;
  uint16_t rmsMilliamps_;
};
#endif
