// ************************************************************
// ESP32 Internet Radio
//
// Copyright (c) 2025-2026 Ian Sparkes. All rights reserved.
// Non-commercial use with attribution - see LICENSE at the repository root.
// Links against third-party components distributed under their own licenses,
// some of them GPL-3.0; see clause 6 of LICENSE.
// ************************************************************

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

// -------------------------------------------------------------------------------
// Pin assignment. These follow the board in ../Hardware (InternetRadio.kicad_pcb),
// net names in comments so a pin can be traced back to the schematic.
// -------------------------------------------------------------------------------

// Status LED. Driven through R8 into D5, whose cathode goes to ground, so a
// HIGH lights it.                                                 net BUILTIN_LED
#define LED_PIN 2

// Level that lights the onboard LED. Boards that wire the LED between 3V3 and
// the pin light it when the pin is LOW - set this to LOW on such a board.
#define LED_ON_LEVEL HIGH

// Menu system pins. All of these arrive on the OLED connector SV1, which carries
// the display's I2C bus, its integrated encoder and the two buttons.
#define PIN_ENC_CLK     25   // net ENC_A
#define PIN_ENC_DT      33   // net ENC_B
#define PIN_ENC_SW      26   // net ENC_BTN
#define PIN_BTN_CONFIRM 13   // net BTN_CONF
// Like the confirm button and the encoder, the back button relies on the
// ESP32's internal pull-up - MenuSystem::begin() sets INPUT_PULLUP for any pin
// below 34. There is no external pull-up on the board.
#define PIN_BTN_BACK    32   // net BTN_BACK

// I2S pins to the PCM5102A (U3). Its SCK is tied to ground, so the DAC runs off
// its internal PLL and no master clock is needed.
#define I2S_BCLK   4    // "BCK"            net BCK
#define I2S_LRC    19   // "LRCK" or "WS"   net LRCK
#define I2S_DOUT   18   // "DIN"            net DIN

// PCM5102A soft mute. GPIO12's internal pull-down (on from reset) holds XSMT
// low, so the DAC powers up muted and stays silent until this pin is driven
// HIGH. There is no external resistor: the PCM5102A has no internal pull of its
// own, so this pin is what keeps XSMT defined.                          net XSMT
// GPIO12 is also the flash-voltage strapping pin: it must read LOW at power-on
// or the ESP32 selects 1.8 V flash and will not boot. Never pull it up.
#define PIN_DAC_XSMT 12

// Data line of the WS2812B RGB LED (D4).                              net LED_DATA
#define PIN_RGB_LED 21

// I2C to the OLED. Not the ESP32 defaults (21/22) on this board - GPIO 21 drives
// the RGB LED - so Wire.begin() must always be given these explicitly.
#define SDAint    14   // net SDA
#define SCLint    27   // net SCL

// UART0, brought out on the serial header SV2
#define RX0Pin    3    // net RXD
#define TX0Pin    1    // net TXD

#define SCREEN_WIDTH 128 // OLED display width, in pixels
#define SCREEN_HEIGHT 64 // OLED display height, in pixels

// ----------------------------------------------------------------
