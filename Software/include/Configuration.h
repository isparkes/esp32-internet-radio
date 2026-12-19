// ************************************************************
// ESP32 Internet Radio
//
// Copyright (c) 2025-2026 Ian Sparkes. All rights reserved.
// Non-commercial use with attribution - see LICENSE at the repository root.
// Links against third-party components distributed under their own licenses,
// some of them GPL-3.0; see clause 6 of LICENSE.
// ************************************************************

#pragma once

// Uses PlatformIO package ESP32 v6.9.0

// -------------------------------------------------------------------------------
// This files hold high level hardware configurations
// -------------------------------------------------------------------------------


// -------------------------------------------------------------------------------
#define SOFTWARE_VERSION "INR-ESP32 1.0.1.0"

// Add debug statments to code - needs extra space
#define DEBUG                       // DEBUG | DEBUG_OFF

// -------------------------------------------------------------------------------

// The OLED type is NOT set here. It selects the driver class the menu system
// is built against, so it has to be a compiler flag rather than a #define in
// a header - see the note at the top of include/MenuDisplay.h. Set it in
// platformio.ini:
//
//   -DMENU_DISPLAY_SH1106     1.3" panels
//   -DMENU_DISPLAY_SSD1306    0.96" and 2.42" panels

// -------------------------------------------------------------------------------

#define FEATURE_MENU

// -------------------------------------------------------------------------------

#define MENU_TITLE "INet Radio"

#define MAX_GAIN 1.20                               // Max gain value before we clip
#define VOLUME_STEPS 10                             // Number of volume steps
#define VOLUME_STEP_SIZE (MAX_GAIN / VOLUME_STEPS)  // Volume step size
#define DEFAULT_GAIN VOLUME_STEP_SIZE*3             // Default gain on start up

#define DEFAULT_OLED_BLANK_MINS 0                   // OLED blanking timeout, 0 = never blank
#define MAX_OLED_BLANK_MINS 60                      // Longest selectable blanking timeout

#define DEFAULT_AUDIO_BALANCE 0                     // Stereo balance, 0 = centre
#define MAX_AUDIO_BALANCE 100                       // Full left (-) / full right (+)
#define AUDIO_BALANCE_STEP 5                        // Balance menu adjustment step

#define DEFAULT_VOLUME 10                           // Volume 0-100 before anything is saved
#define DEFAULT_STATION 0                           // Station index before anything is saved
#define DEFAULT_PLAY_ON_START false                 // Start playing at boot