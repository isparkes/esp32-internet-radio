// ************************************************************
// ESP32 Internet Radio
//
// Copyright (c) 2025-2026 Ian Sparkes. All rights reserved.
// Non-commercial use with attribution - see LICENSE at the repository root.
// Links against third-party components distributed under their own licenses,
// some of them GPL-3.0; see clause 6 of LICENSE.
// ************************************************************

/*
 * MenuDisplay.h
 *
 * Display type abstraction for the menu system.
 *
 * The menu core talks to the panel through the MenuDisplay typedef and the
 * MENU_COLOR_* macros, so the same menu code drives either an SH1106 (1.3")
 * or an SSD1306 (0.96" / 2.42") OLED. The two Adafruit drivers share the
 * Adafruit_GFX drawing API but differ in their begin() signature, their
 * colour constants and their brightness control, so those three things are
 * wrapped here and nowhere else.
 *
 * SELECTING THE PANEL
 *
 * Define exactly one of these as a COMPILER FLAG, in platformio.ini:
 *
 *   build_flags = -DMENU_DISPLAY_SH1106
 *   build_flags = -DMENU_DISPLAY_SSD1306
 *
 * It must be a build flag rather than a #define in an application header.
 * The typedef below changes the layout of every class that holds a display
 * pointer, so if one translation unit saw a different setting from another
 * the result would be a silent ODR violation rather than a build error.
 * Taking it from the build flags means every file in the build gets the
 * same answer no matter what include order it uses.
 *
 * If neither is defined the SH1106 is assumed, which is safe for the same
 * reason: the default depends only on the build flags, so it resolves
 * identically in every translation unit.
 */

#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>

#if defined(MENU_DISPLAY_SH1106) && defined(MENU_DISPLAY_SSD1306)
  #error "Define only one of MENU_DISPLAY_SH1106 / MENU_DISPLAY_SSD1306"
#endif

#if !defined(MENU_DISPLAY_SH1106) && !defined(MENU_DISPLAY_SSD1306)
  #define MENU_DISPLAY_SH1106
#endif

// Default I2C address for both panel types
#ifndef MENU_DISPLAY_I2C_ADDRESS
  #define MENU_DISPLAY_I2C_ADDRESS 0x3C
#endif

// ----------------------------------------------------------------------------
// SH1106 - 1.3" panels
// ----------------------------------------------------------------------------
#if defined(MENU_DISPLAY_SH1106)

#include <Adafruit_SH110X.h>

typedef Adafruit_SH1106G MenuDisplay;

#define MENU_COLOR_WHITE SH110X_WHITE
#define MENU_COLOR_BLACK SH110X_BLACK

// Construct the driver for a panel of this size on the shared Wire bus.
inline MenuDisplay *menuDisplayCreate(uint8_t width, uint8_t height, int8_t resetPin)
{
  return new Adafruit_SH1106G(width, height, &Wire, resetPin);
}

// Bring the panel up. Wire.begin() has already been called with the pins the
// caller asked for, so the driver must not re-initialise the peripheral.
inline bool menuDisplayBegin(MenuDisplay *display)
{
  return display->begin(MENU_DISPLAY_I2C_ADDRESS, true);
}

// The SH1106 takes a real 0-255 contrast value.
inline void menuDisplaySetContrast(MenuDisplay *display, uint8_t contrast)
{
  display->setContrast(contrast);
}

// ----------------------------------------------------------------------------
// SSD1306 - 0.96" and 2.42" panels
// ----------------------------------------------------------------------------
#elif defined(MENU_DISPLAY_SSD1306)

#include <Adafruit_SSD1306.h>

typedef Adafruit_SSD1306 MenuDisplay;

#define MENU_COLOR_WHITE SSD1306_WHITE
#define MENU_COLOR_BLACK SSD1306_BLACK

inline MenuDisplay *menuDisplayCreate(uint8_t width, uint8_t height, int8_t resetPin)
{
  return new Adafruit_SSD1306(width, height, &Wire, resetPin);
}

// periphBegin is false on purpose: Adafruit_SSD1306 would otherwise call
// Wire.begin() with no arguments, which on the ESP32 can drop the custom
// SDA/SCL pins the caller passed to MenuSystem::begin().
inline bool menuDisplayBegin(MenuDisplay *display)
{
  return display->begin(SSD1306_SWITCHCAPVCC, MENU_DISPLAY_I2C_ADDRESS, true, false);
}

// Adafruit_SSD1306 exposes no contrast register, only a two-level dim(). Map
// the lower half of the range onto dim so callers get a usable approximation
// of the SH1106 behaviour rather than nothing at all.
inline void menuDisplaySetContrast(MenuDisplay *display, uint8_t contrast)
{
  display->dim(contrast < 128);
}

#endif
