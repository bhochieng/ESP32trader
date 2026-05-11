// =============================================================================
//  LedFX.h — Non-blocking NeoPixel status dashboard
// =============================================================================
#pragma once

#include <Adafruit_NeoPixel.h>
#include "config.h"

// ---------------------------------------------------------------------------
//  Colour constants (low brightness — headless operation)
// ---------------------------------------------------------------------------
namespace Colour {
  inline uint32_t make(uint8_t r, uint8_t g, uint8_t b) {
    extern Adafruit_NeoPixel _led;   // defined in LedFX.cpp
    return _led.Color(r, g, b);
  }
  constexpr uint32_t OFF    = 0;
  // Full values resolved at runtime via setLED(); these are convenience tags.
}

// ---------------------------------------------------------------------------
//  LED effect modes
// ---------------------------------------------------------------------------
enum class LedMode {
  BREATHE_YELLOW,   // Initialising — slow yellow breathe
  HEARTBEAT_WHITE,  // Idle — dim white blip every 4 s
  PULSE_RED,        // Error / Safe Mode — slow red pulse
  OFF
};

// ---------------------------------------------------------------------------
//  Public API
// ---------------------------------------------------------------------------
void ledInit();
void ledSetMode(LedMode m);
void ledUpdate();                         // call every loop() tick
void ledBlink(uint8_t r, uint8_t g, uint8_t b, uint8_t times); // blocking trade flash
void ledSet(uint8_t r, uint8_t g, uint8_t b);
void ledOff();