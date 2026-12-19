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
#include "Globals.h"
#include "utilities.h"
#include "wps.h"
#include <ESPmDNS.h>
#include "WebManager.h"
#include <DNSServer.h>
#include "DebugManager.h"


const byte    DNS_PORT                = 53;

// Phases of the no-network acquisition cycle - see armAcquisition()
enum WiFiAcqPhase : uint8_t {
  WIFI_ACQ_OFF = 0,  // not acquiring
  WIFI_ACQ_ARMED,    // giving the saved network its grace period first
  WIFI_ACQ_WPS,      // listening for a WPS push
  WIFI_ACQ_PORTAL    // setup portal open
};

class WiFiManager_ {
  private:
    WiFiManager_() = default; // Make constructor private

  public:
    static WiFiManager_ &getInstance(); // Accessor for singleton instance

    WiFiManager_(const WiFiManager_ &) = delete; // no copying
    WiFiManager_ &operator=(const WiFiManager_ &) = delete;

  public:
    void setUpWiFi();

    void connectToLastAP();
    bool connectWithWPS();
    void openAccessPortal();
    void startSmartConfig();

    void startWiFiServices();
    void startWiFiServicesPortal();
    void resetWiFiCredentials();
    bool wifiCredentialsReceived();
    void disconnectWiFi();

    void startScanWiFiNetworks();
    void requestScanWiFiNetworks();

    // No-network acquisition cycle
    void armAcquisition(unsigned long graceSecs);
    void stopAcquisition();
    bool isAcquiring();
    WiFiAcqPhase acquisitionPhase();
    unsigned int acquisitionSecsLeft();
    void portalEngaged();
    bool isPortalEngaged();

    void wifiOncePerLoop();
    int getLastScanResultCount();
    String getLastScanResultSSID(int index);
    void wifiBeginWithCredentials();
    void saveWiFiCredentials(String newWiFiSSID, String newWiFiPassword);
    void processScanResults();

    // For captive portal
    void startDNSD();
    void stopDNSD();
    void manageDNSInOpenAP();

  private:
    bool _isOpenAP = false;
    // Set from the web server task, acted on in the main loop - see
    // requestScanWiFiNetworks()
    volatile bool _scanRequested = false;
    // Results of the scan now in the driver have already been taken
    bool _scanResultsTaken = false;

    // No-network acquisition cycle
    WiFiAcqPhase  _acqPhase    = WIFI_ACQ_OFF;
    unsigned long _acqPhaseEnd = 0;          // millis() when this phase is up
    // Set from the web server task when somebody loads the portal page
    volatile bool _portalEngaged = false;
    void beginAcqPhase(WiFiAcqPhase phase);
    void updateAcquisition();
    void closeAccessPortal();
    std::unique_ptr<DNSServer>        dnsServer;    

    // For resolving names to esp32xxxxx.local
    void startMDNS();
};

extern WiFiManager_ &wifiManager;