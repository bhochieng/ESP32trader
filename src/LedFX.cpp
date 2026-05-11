// =============================================================================
//  LedFX.cpp — Non-blocking NeoPixel status dashboard implementation
// =============================================================================
#include "LedFX.h"
#include <Arduino.h>

// Pixel driver — accessible via extern in LedFX.h colour helpers
Adafruit_NeoPixel _led(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

// ---------------------------------------------------------------------------
//  Internal state
// ---------------------------------------------------------------------------
static LedMode   _mode      = LedMode::OFF;
static uint32_t  _lastTick  = 0;
static int       _step      = 0;
static bool      _dir       = true;   // true = brightening

// ---------------------------------------------------------------------------
//  Helpers
// ---------------------------------------------------------------------------
static void _show(uint8_t r, uint8_t g, uint8_t b) {
  _led.setPixelColor(0, _led.Color(r, g, b));
  _led.show();
}

// ---------------------------------------------------------------------------
//  Public implementations
// ---------------------------------------------------------------------------
void ledInit() {
  _led.begin();
  _led.setBrightness(80);
  _led.clear();
  _led.show();
}

void ledSetMode(LedMode m) {
  _mode     = m;
  _step     = 0;
  _dir      = true;
  _lastTick = 0;
}

void ledSet(uint8_t r, uint8_t g, uint8_t b) { _show(r, g, b); }
void ledOff()                                  { _show(0, 0, 0); }

// Blocking rapid-blink — only called on trade confirmation (~250 ms total)
void ledBlink(uint8_t r, uint8_t g, uint8_t b, uint8_t times) {
  for (uint8_t i = 0; i < times; i++) {
    _show(r, g, b); delay(25);
    _show(0, 0, 0); delay(25);
    yield();
  }
}

void ledUpdate() {
  uint32_t now = millis();

  switch (_mode) {

    // Smooth breathing yellow (boot / WiFi init)
    case LedMode::BREATHE_YELLOW:
      if (now - _lastTick < 15) break;
      _lastTick = now;
      if (_dir) { _step += 3; if (_step >= 120) _dir = false; }
      else      { _step -= 3; if (_step <=   0) _dir = true;  }
      _show((uint8_t)_step, (uint8_t)(_step * 0.75f), 0);
      break;

    // Brief dim-white blip every 4 s (heartbeat)
    case LedMode::HEARTBEAT_WHITE:
      if (now - _lastTick < 4000) break;
      _lastTick = now;
      _show(60, 60, 60); delay(40); _show(0, 0, 0);
      yield();
      break;

    // Slow red pulse (error / safe mode)
    case LedMode::PULSE_RED:
      if (now - _lastTick < 20) break;
      _lastTick = now;
      if (_dir) { _step += 4; if (_step >= 180) _dir = false; }
      else      { _step -= 4; if (_step <=   0) _dir = true;  }
      _show((uint8_t)_step, 0, 0);
      break;

    case LedMode::OFF:
    default:
      _show(0, 0, 0);
      break;
  }
}