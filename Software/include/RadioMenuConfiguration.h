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
#include "ESP32MenuSystem.h"
#include "Defs.h"
#include "Globals.h"
#include "DebugManager.h"
#include "RadioOutputManager.h"
#include "WiFiManager.h"
#include "SpiffsStorage.h"
#include "utilities.h"

extern MenuSystem menuSystem;
extern StatusData radioStatus;
extern MenuItem* mainMenu;
extern MenuItem* audioMenu;
extern MenuItem* stationsMenu;
extern MenuItem* wifiMenu;
extern MenuItem* systemMenu;

// Menu building
void buildRadioMenus();
void buildAudioMenuDynamic();
void buildStationsMenuDynamic();
void buildWifiMenuDynamic();
void buildSystemMenuDynamic();

// Display blanking
void applyOledBlanking();

// Menu loop functions
void menuOncePerLoop();
void menuOncePerSecond();

// Status screen
void renderRadioStatus(MenuDisplay* display, uint8_t width, uint8_t height);
bool handleStatusInput(ButtonEvent event);
void handleStatusEncoder(int delta);
