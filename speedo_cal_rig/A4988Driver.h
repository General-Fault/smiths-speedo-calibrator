#pragma once
#include "StepperDriver.h"

// A4988 (and pin-compatible DRV8825 for 1..16 microsteps).
// Current limit is set with the module's VREF pot:  I_trip = VREF / (8 * R_sense)
// RESET and SLEEP are driven HIGH here, so the usual RESET-SLEEP jumper isn't needed.
class A4988Driver : public StepDirDriver {
public:
  A4988Driver(int stepPin, int dirPin, int enPin, int ms1, int ms2, int ms3,
              int resetPin, int sleepPin, uint16_t microsteps)
    : StepDirDriver(stepPin, dirPin, enPin, microsteps),
      ms1_(ms1), ms2_(ms2), ms3_(ms3), resetPin_(resetPin), sleepPin_(sleepPin) {}

  const char *name() const override { return "A4988"; }

protected:
  bool configure() override {
    bool m1, m2, m3;
    switch (microsteps_) {          // A4988 table: MS1 MS2 MS3
      case 1:  m1 = 0; m2 = 0; m3 = 0; break;
      case 2:  m1 = 1; m2 = 0; m3 = 0; break;
      case 4:  m1 = 0; m2 = 1; m3 = 0; break;
      case 8:  m1 = 1; m2 = 1; m3 = 0; break;
      case 16: m1 = 1; m2 = 1; m3 = 1; break;
      default: return false;
    }
    setPin(ms1_, m1);
    setPin(ms2_, m2);
    setPin(ms3_, m3);
    setPin(resetPin_, true);
    setPin(sleepPin_, true);
    delay(2);                       // A4988 needs ~1 ms after leaving sleep before stepping
    return true;
  }

private:
  int ms1_, ms2_, ms3_, resetPin_, sleepPin_;
};
