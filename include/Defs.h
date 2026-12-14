#pragma once

#include "Configuration.h"
#include <Arduino.h>

// -------------------------------------------------------------------------------

// Task watchdog timeout, seconds. Must comfortably exceed the longest blocking
// call made from the main loop - opening a stream can sit in the HTTP connect
// for ~5s (longer for https), so 5s would trip on a slow station.
#define WDT_TIMEOUT 15

#define SERIAL_BAUD_RATE 115200

// WiFi acquisition. The radio is no use without a network, so a start with no
// connection drops into a cycle: listen for a WPS push, then open the setup
// portal, over and over until it gets on air. The grace period is how long a
// saved network has to answer before that cycle takes over.
#define WIFI_WPS_PHASE_SECS     60
#define WIFI_PORTAL_PHASE_SECS  120
#define WIFI_CONNECT_GRACE_SECS 20

// Onboard LED 
#define LED_PIN 2

// Level that lights the onboard LED. Boards that wire the LED between 3V3 and
// the pin light it when the pin is LOW - set this to LOW on such a board.
#define LED_ON_LEVEL HIGH

// Menu system pin names (for clarity in menu code)
#define PIN_ENC_CLK     26
#define PIN_ENC_DT      14
#define PIN_ENC_SW      27
#define PIN_BTN_CONFIRM 13
#define PIN_BTN_BACK    4

// I2S Pins
#define I2S_BCLK   33   // "BCK" 
#define I2S_LRC    23   // "LRCK" or "WS"
#define I2S_DOUT   25   // "DIN"

// Internally defined - so we don't reaassign them here
#define SDAint    21
#define SCLint    22
#define RX0Pin    3
#define TX0Pin    1

#define SCREEN_WIDTH 128 // OLED display width, in pixels
#define SCREEN_HEIGHT 64 // OLED display height, in pixels

// ----------------------------------------------------------------
