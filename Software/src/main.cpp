// ************************************************************
// ESP32 Internet Radio
//
// Copyright (c) 2025-2026 Ian Sparkes. All rights reserved.
// Non-commercial use with attribution - see LICENSE at the repository root.
// Links against third-party components distributed under their own licenses,
// some of them GPL-3.0; see clause 6 of LICENSE.
// ************************************************************

#include <WiFi.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>

#include "main.h"
#include "Globals.h"
#include "utilities.h"
#include "RadioMenuConfiguration.h"

// ************************************************************
// Set up the unit
// ************************************************************
void setup() {
  Serial.begin(SERIAL_BAUD_RATE);

  // First thing up: the status LED, flashing rapidly to show the board is alive
  startLed();

  // The RGB LED starts red - nothing is playing yet
  startRgbLed();

  #ifdef FEATURE_MENU
  menuSystem.showSplash(SDAint, SCLint);
  #endif

  #ifdef DEBUG
  // Debug for 10 minutes
  debugManager.setDebugAutoOff(600);
  #endif

  // -------------------------------------------------------------------------

  nowMillis = millis();

  // -------------------------------------------------------------------------

  // Check for PSRAM
  if (psramFound()) {
    debugMsgInr("PSRAM found: " + String(ESP.getPsramSize() / 1024) + " KB total, " + String(ESP.getFreePsram() / 1024) + " KB free");
  } else {
    debugMsgInr("WARNING: No PSRAM detected");
  }

  // -------------------------------------------------------------------------

  // Measure the sketch now, while nothing else is using the flash. The call
  // verifies the whole app image, so it is slow - doing it here means the
  // Build Info screen and the diagnostics page can read it for free later.
  debugMsgInr("Sketch size: " + String(getSketchSizeCached() / 1024) + " KB of " + String(getAppPartitionSize() / 1024) + " KB");

  // -------------------------------------------------------------------------

  debugMsgInr("Start up SPIFFS");

  // Initialize SPIFFS
  if(!SPIFFS.begin(true)){
    debugMsgInr("An Error has occurred while mounting SPIFFS");
    return;
  }

  bool statsLoaded = spiffsStorage.getStatsFromSpiffs();

  if (!statsLoaded) {
    debugMsgInr("SPIFFS storage: read stats failed");
    spiffsStorage.saveStatsToSpiffs();
  }

  bool configloaded = spiffsStorage.getConfigFromSpiffs();

  if (configloaded) {
    debugMsgInr("SPIFFS storage: Loaded");
  } else {
    debugMsgInr("SPIFFS storage: read config failed - do factory reset");
    resetOptions();
    spiffsStorage.saveConfigToSpiffs();
  }

  // -------------------------------------------------------------------------

  #ifdef FEATURE_MENU
  debugMsgInr("Starting Menu System");
  if (!menuSystem.begin(SDAint, SCLint,
                       PIN_ENC_CLK, PIN_ENC_DT,
                       PIN_BTN_CONFIRM, PIN_BTN_BACK,
                       PIN_ENC_SW)) {
    debugMsgInr("Failed to initialize menu system!");
  } else {
    debugMsgInr("Menu system initialized successfully");
    buildRadioMenus();
    menuSystem.setRootMenu(mainMenu);
    menuSystem.setStatusData(&radioStatus);
    menuSystem.setStatusRenderCallback(renderRadioStatus);
    menuSystem.setStatusInputCallback(handleStatusInput);
    menuSystem.setStatusEncoderCallback(handleStatusEncoder);
    menuSystem.setMenuTimeout(10000);
    applyOledBlanking();
    menuSystem.showStatusScreen();
  }
  #endif

  // -------------------------------------------------------------------------
  
  debugMsgInr("Initialising WiFi");
  wifiManager.setUpWiFi();

  if (cc->WifiOnAtStart && wifiManager.wifiCredentialsReceived()) {
    debugMsgInr("Connecting to previous AP");    
    wifiManager.connectToLastAP();

    // If the saved network does not answer, go looking for one instead - the
    // radio cannot play anything without a connection
    wifiManager.armAcquisition(WIFI_CONNECT_GRACE_SECS);
  } else {
    if (!cc->WifiOnAtStart) {
      // WiFi was deliberately turned off for this start, so leave it off
      debugMsgInr("Skipping connect to previous AP - told not to");
    } else if (!wifiManager.wifiCredentialsReceived()) {
      debugMsgInr("Skipping connect to previous AP - no AP defined");

      // Nothing to connect to - start acquiring a network straight away
      wifiManager.armAcquisition(0);
    }
  }

  // -------------------------------------------------------------------------

  debugMsgInr("Initialising Audio");

  // The audio task runs on core 1. mp3->loop() can block on network I/O,
  // which would starve the core 1 idle task and trigger its WDT.
  // Core 0 is left entirely to WiFi.
  disableCore1WDT();

  radioOutputManager.initializeAudioOutput();
  radioOutputManager.playStartupJingle();

  if (cc->playOnStart) {
    radioOutputManager.requestAutoPlay();
  }

  // -------------------------------------------------------------------------

  // Arm the task watchdog on the loop task. Everything slow and blocking
  // (WiFi association, SPIFFS, audio init) is behind us by this point.
  enableWatchdog();

  debugMsgInr("Startup done");
}


// ************************************************************
// Main loop
// ************************************************************
void loop() {


  nowMillis = millis();

  if (lastSecondStartMillis > nowMillis) {
    // rollover
    lastSecondStartMillis = 0;
  }

  // -------------------------------------------------------------------------------

  performOncePerLoopProcessing();

  if (lastSecond != second()) {
    lastSecond = second();
    performOncePerSecondProcessing();

    if ((second() == 0) && (!triggeredThisSec)) {
      if ((minute() == 0)) {
        if (hour() == 0) {
          performOncePerDayProcessing();
        }
        performOncePerHourProcessing();
      }
      performOncePerMinuteProcessing();
    }

    // Make sure we don't call multiple times
    triggeredThisSec = true;
    if ((second() > 0) && triggeredThisSec) {
      triggeredThisSec = false;
    }
  }
}




// ************************************************************
// Called every 10mS or so
// ************************************************************
void performOncePerLoopProcessing() {
  
  // -------------------------------------------------------------------------------
  // Audio loop must run as frequently as possible to avoid choppy playback
  radioOutputManager.audioOncePerLoop();

  // -------------------------------------------------------------------------------

  // Status LED: slow flash while playing, medium flash while resyncing,
  // otherwise dark
  if (radioOutputManager.isPlaying()) {
    setLedFlashType(LED_MODE_PLAYING);
  } else if (radioOutputManager.isReconnecting()) {
    setLedFlashType(LED_MODE_RESYNC);
  } else {
    setLedFlashType(LED_MODE_OFF);
  }
  ledOncePerLoop();

  // -------------------------------------------------------------------------------

  // RGB LED: green while playing an http stream, blue for https, red otherwise.
  // Reconnecting counts as stopped here - no audio is coming out.
  if (radioOutputManager.isPlaying()) {
    setRgbLedMode(radioOutputManager.isSecureStream() ? RGB_MODE_HTTPS : RGB_MODE_HTTP);
  } else {
    setRgbLedMode(RGB_MODE_STOPPED);
  }

  // -------------------------------------------------------------------------------

  // OTA polling - every 500ms is more than responsive enough
  static unsigned long lastOTACheck = 0;
  if (nowMillis - lastOTACheck >= 500) {
    lastOTACheck = nowMillis;
    webManager.handleOTA();
  }

  // -------------------------------------------------------------------------------

  wifiManager.manageDNSInOpenAP();
  wifiManager.wifiOncePerLoop();

  // -------------------------------------------------------------------------------

  // Throttle menu/display updates - OLED I2C is slow and starves the audio decoder
  #ifdef FEATURE_MENU
  static unsigned long lastMenuUpdate = 0;
  if (nowMillis - lastMenuUpdate >= 50) {  // ~20fps is plenty for UI
    lastMenuUpdate = nowMillis;
    menuOncePerLoop();
  }
  #endif

  // -------------------------------------------------------------------------------

  // Calculate the intra second millis
  secsDeltaAbs = (nowMillis - lastSecondStartMillis);
  if (secsDeltaAbs > 1000) {secsDeltaAbs = 1000;}
  if (secsDeltaAbs < 0) {secsDeltaAbs = 0;}
  upOrDown = (second() % 2) == 0;
  
  if (upOrDown) {
    secsDelta = secsDeltaAbs;
  } else {
    secsDelta = 1000 - secsDeltaAbs;
  }
}

// ************************************************************
// Called once per second. Trigger all the things that do
// Not need processing continuously multiple times per second
// ************************************************************
void performOncePerSecondProcessing() {
  lastSecondStartMillis = nowMillis;

  // -------------------------------------------------------------------------------

  // Service the menu
  #ifdef FEATURE_MENU
  menuOncePerSecond();
  #endif

  // -------------------------------------------------------------------------------
  
  debugManager.debugAutoOffCheck();

  // -------------------------------------------------------------------------------

  // Usage stats: accumulate play time a second at a time, so part minutes either
  // side of a start or stop are not lost
  static unsigned int playtimeSecs = 0;
  if (radioOutputManager.isPlaying()) {
    if (++playtimeSecs >= 60) {
      playtimeSecs -= 60;
      cs->playtimeMins++;
    }
  }

  // -------------------------------------------------------------------------------

  feedWatchdog();
}

// ************************************************************
// Called once per minute
// ************************************************************
void performOncePerMinuteProcessing() {
  debugMsgInr("---> OncePerMinuteProcessing");
  // Usage stats
  cs->uptimeMins++;
}

// ************************************************************
// Called once per hour
// ************************************************************
void performOncePerHourProcessing() {
  debugMsgInr("---> OncePerHourProcessing");

  // Flush the usage counters so that at most an hour of play time is lost on a
  // power cut
  spiffsStorage.saveStatsToSpiffs();
}

// ************************************************************
// Called once per day
// ************************************************************
void performOncePerDayProcessing() {
  debugMsgInr("---> OncePerDayProcessing");

  spiffsStorage.saveStatsToSpiffs();
}