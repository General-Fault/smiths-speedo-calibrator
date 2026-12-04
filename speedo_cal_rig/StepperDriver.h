#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------------
//  Abstract stepper driver. The rest of the sketch only talks to this.
// ---------------------------------------------------------------------
class StepperDriver {
public:
  virtual ~StepperDriver() {}
  virtual bool begin() = 0;                 // false = configuration failed
  virtual void enable(bool on) = 0;
  virtual void setDirection(bool reverse) = 0;
  virtual void setStepRate(float hz) = 0;   // microsteps per second; below ~20 Hz = stopped
  virtual uint16_t microsteps() const = 0;
  virtual const char *name() const = 0;
  virtual const char *status() const { return ""; }   // short extra info for the display
};

// ---------------------------------------------------------------------
//  Shared STEP/DIR/EN implementation.
//  Step pulses come from a hardware PWM timer (analogWriteFrequency), so
//  the step rate is exact, jitter-free, and costs no CPU time.
// ---------------------------------------------------------------------
class StepDirDriver : public StepperDriver {
public:
  StepDirDriver(int stepPin, int dirPin, int enPin, uint16_t microsteps)
    : stepPin_(stepPin), dirPin_(dirPin), enPin_(enPin), microsteps_(microsteps) {}

  bool begin() override {
    pinMode(dirPin_, OUTPUT);
    digitalWrite(dirPin_, LOW);
    if (enPin_ >= 0) { pinMode(enPin_, OUTPUT); digitalWrite(enPin_, HIGH); }   // start disabled
    pinMode(stepPin_, OUTPUT);
    digitalWrite(stepPin_, LOW);
    analogWriteResolution(8);
    return configure();
  }

  void enable(bool on) override {
    if (enPin_ >= 0 && on != enabled_) digitalWrite(enPin_, on ? LOW : HIGH);
    enabled_ = on;
  }

  void setDirection(bool reverse) override { digitalWrite(dirPin_, reverse ? HIGH : LOW); }

  void setStepRate(float hz) override {
    if (hz < kMinStepHz) {
      if (stepHz_ > 0) analogWrite(stepPin_, 0);   // hold STEP low
      stepHz_ = 0;
    } else {
      analogWriteFrequency(stepPin_, hz);
      analogWrite(stepPin_, 128);                  // 50% duty
      stepHz_ = hz;
    }
    onRateChange(stepHz_);
  }

  uint16_t microsteps() const override { return microsteps_; }

protected:
  virtual bool configure() { return true; }        // microstep pins, UART setup, ...
  virtual void onRateChange(float hz) { (void)hz; }

  static void setPin(int pin, bool level) {
    if (pin < 0) return;
    pinMode(pin, OUTPUT);
    digitalWrite(pin, level ? HIGH : LOW);
  }

  int stepPin_, dirPin_, enPin_;
  uint16_t microsteps_;
  bool enabled_ = false;
  float stepHz_ = 0;
  static constexpr float kMinStepHz = 20.0f;
};
