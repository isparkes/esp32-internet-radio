// ************************************************************
// ESP32 Internet Radio
//
// Copyright (c) 2025-2026 Ian Sparkes. All rights reserved.
// Non-commercial use with attribution - see LICENSE at the repository root.
// Links against third-party components distributed under their own licenses,
// some of them GPL-3.0; see clause 6 of LICENSE.
// ************************************************************

#pragma once

#include <memory>
#include <ESPAsyncWebServer.h>
#include "Globals.h"
#include "utilities.h"
#include "DebugManager.h"
#include "DNSServer.h"

class WebManager_ {
  private:
    WebManager_() = default; // Make constructor private

  public:
    static WebManager_ &getInstance(); // Accessor for singleton instance

    WebManager_(const WebManager_ &) = delete; // no copying
    WebManager_ &operator=(const WebManager_ &) = delete;
    
    // Turn off or on logging
    void setDebugOutput(bool newDebug);
  public:
    void begin();
    void beginPortal();
    void startOTA();
    void handleOTA();
  private:
};

extern AsyncWebServer server;

extern WebManager_ &webManager;