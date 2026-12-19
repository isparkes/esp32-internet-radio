// ************************************************************
// ESP32 Internet Radio
//
// Copyright (c) 2025-2026 Ian Sparkes. All rights reserved.
// Non-commercial use with attribution - see LICENSE at the repository root.
// Links against third-party components distributed under their own licenses,
// some of them GPL-3.0; see clause 6 of LICENSE.
// ************************************************************

#include "RgbLedManager.h"

// Last colour written. Starts at an impossible value so the first call to
// setRgbLedMode() always reaches the hardware, whatever mode it asks for.
static byte rgbMode = 0xFF;

// ************************************************************
// Bring the RGB LED up. Called from setup() alongside startLed().
//
// neopixelWrite() sets the pin up by itself on its first call, so there is no
// pinMode() here - this just puts the LED into a known state. The board boots
// with the player stopped, so that state is red.
// ************************************************************
void startRgbLed() {
  setRgbLedMode(RGB_MODE_STOPPED);
}

// ************************************************************
// Select the colour. A mode that is already showing costs nothing, so this is
// safe to call from the main loop on every pass.
// ************************************************************
void setRgbLedMode(byte mode) {
  if (mode == rgbMode) return;

  rgbMode = mode;

  switch (mode) {
    case RGB_MODE_HTTP: {
      neopixelWrite(PIN_RGB_LED, 0, RGB_LED_LEVEL, 0);
      break;
    }
    case RGB_MODE_HTTPS: {
      neopixelWrite(PIN_RGB_LED, 0, 0, RGB_LED_LEVEL);
      break;
    }
    default: {
      // RGB_MODE_STOPPED, and anything unrecognised
      neopixelWrite(PIN_RGB_LED, RGB_LED_LEVEL, 0, 0);
      break;
    }
  }
}
