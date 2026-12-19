// ************************************************************
// ESP32 Internet Radio
//
// Copyright (c) 2025-2026 Ian Sparkes. All rights reserved.
// Non-commercial use with attribution - see LICENSE at the repository root.
// Links against third-party components distributed under their own licenses,
// some of them GPL-3.0; see clause 6 of LICENSE.
// ************************************************************

#pragma once

#include <Arduino.h>
#include "Defs.h"

// ************************************************************
// WS2812B status LED (D4, driven from PIN_RGB_LED)
//
// A single addressable LED showing, at a glance, what the player is doing:
//
//   red    - stopped
//   green  - playing an http stream
//   blue   - playing an https stream
//
// Written with the core's neopixelWrite(), which clocks the 24 bits out over
// the RMT peripheral. That takes about 30us and needs no extra library, but it
// is a blocking call, so the LED is only written when the colour actually
// changes rather than on every pass of the main loop.
// ************************************************************
#define RGB_MODE_STOPPED 0   // Player stopped - red
#define RGB_MODE_HTTP    1   // Playing an http stream - green
#define RGB_MODE_HTTPS   2   // Playing an https stream - blue

// Brightness of the lit channel, 0-255. A WS2812B at full scale is painfully
// bright on a desk, and the draw is wasted on an indicator, so keep it low.
#define RGB_LED_LEVEL 32

// ************************************************************
// Public prototypes
// ************************************************************
void startRgbLed();
void setRgbLedMode(byte mode);
