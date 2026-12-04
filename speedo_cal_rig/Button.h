#pragma once
#include <Arduino.h>

// Debounced pushbutton between a pin and GND (internal pull-up).
// Kept in a header so the Arduino IDE's auto-generated function prototypes
// can see the type (they are inserted above any types declared in the .ino).
struct Button {
  int pin = -1;
  bool state = false, raw = false;      // true = pressed
  bool pressedEdge = false, releasedEdge = false;
  uint32_t rawChangedAt = 0, pressedAt = 0, lastRepeat = 0;

  void begin(int p) { pin = p; pinMode(pin, INPUT_PULLUP); }

  void update() {
    pressedEdge = releasedEdge = false;
    bool r = (digitalRead(pin) == LOW);
    uint32_t now = millis();
    if (r != raw) { raw = r; rawChangedAt = now; }
    if (r != state && now - rawChangedAt >= 15) {        // 15 ms debounce, non-blocking
      state = r;
      if (state) { pressedEdge = true; pressedAt = lastRepeat = now; }
      else releasedEdge = true;
    }
  }
  uint32_t heldMs() const { return state ? millis() - pressedAt : 0; }
};
