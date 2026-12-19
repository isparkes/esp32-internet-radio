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
#include <ArduinoJson.h>
#include <WiFi.h>
#include "Defs.h"
#include "DebugManager.h"
#include "RadioOutputManager.h"


// void initwifi();
// void StartPlaying();
// void StopPlaying();
// void MDCallback(void *cbData, const char *type, bool isUnicode, const char *string);
// void StatusCallback(void *cbData, int code, const char *string);

void performOncePerLoopProcessing();
void performOncePerSecondProcessing();
void performOncePerMinuteProcessing();
void performOncePerHourProcessing();
void performOncePerDayProcessing();

