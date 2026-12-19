// ************************************************************
// ESP32 Internet Radio
//
// Copyright (c) 2025-2026 Ian Sparkes. All rights reserved.
// Non-commercial use with attribution - see LICENSE at the repository root.
// Links against third-party components distributed under their own licenses,
// some of them GPL-3.0; see clause 6 of LICENSE.
// ************************************************************

#include "WiFiManager.h"
#include "RadioMenuConfiguration.h"

// Most SSIDs offered on the setup portal's network list
#define MAX_PORTAL_SSIDS 20

// ************************************************************
// Utility: Set up WPS
// ************************************************************
void wpsInitConfig()
{
  wps_config.wps_type = ESP_WPS_MODE;
  strcpy(wps_config.factory_info.manufacturer, ESP_MANUFACTURER);
  strcpy(wps_config.factory_info.model_number, ESP_MODEL_NUMBER);
  strcpy(wps_config.factory_info.model_name, ESP_MODEL_NAME);
  strcpy(wps_config.factory_info.device_name, ESP_DEVICE_NAME);
}

// ************************************************************
// WiFi event handler
// ************************************************************
void WiFiEvent(WiFiEvent_t event, arduino_event_info_t info)
{
  switch (event)
  {
  case WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_START:
    debugMsgWfm("Station Mode Started");
    break;
  case ARDUINO_EVENT_WIFI_AP_START:
    debugMsgWfm("AP Mode Started");
    wifiManager.startWiFiServicesPortal();
    break;
  case ARDUINO_EVENT_WIFI_STA_GOT_IP:
    debugMsgWfm("Connected to:" + WiFi.SSID() + ", password: " + WiFi.psk());
    debugMsgWfm("IP Address: " + WiFi.localIP().toString());
    debugMsgWfm("MAC Address: " + WiFi.macAddress());
    debugMsgWfm("Host name: " + String(WiFi.getHostname()));
    wifiManager.stopAcquisition();
    wifiManager.saveWiFiCredentials(WiFi.SSID(), WiFi.psk());
    wifiManager.startWiFiServices();
    menuSystem.showFlashMessage(("Connected to\n" + WiFi.SSID()).c_str());
    break;
  case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
    debugMsgWfm("Disconnected from station");
    if (doAutoReconnect) {
      debugMsgWfm("autoreconnect on, trying reconnect");
      WiFi.reconnect();
    }
    break;
  case ARDUINO_EVENT_WPS_ER_SUCCESS:
    debugMsgWfm("WPS Successfull, connecting...");
    esp_wifi_wps_disable();
    menuSystem.showFlashMessage("WPS successful");
    WiFi.begin();
    break;
  case ARDUINO_EVENT_WPS_ER_FAILED:
  case ARDUINO_EVENT_WPS_ER_TIMEOUT:
    // The acquisition cycle gives WPS a fixed window and then hands the radio
    // to the portal. A late failure once that has happened must not restart
    // WPS underneath it - the cycle will come back round to WPS by itself.
    if (wifiManager.acquisitionPhase() == WIFI_ACQ_PORTAL) {
      debugMsgWfm("WPS ended - portal has the radio now");
      esp_wifi_wps_disable();
      break;
    }
    debugMsgWfm(event == ARDUINO_EVENT_WPS_ER_FAILED ? "WPS Failed, retrying"
                                                     : "WPS Timedout, retrying");
    if (!wifiManager.isAcquiring()) {
      menuSystem.showFlashMessage(event == ARDUINO_EVENT_WPS_ER_FAILED
                                    ? "WPS failed, retrying"
                                    : "WPS timeout, retrying");
    }
    esp_wifi_wps_disable();
    esp_wifi_wps_enable(&wps_config);
    esp_wifi_wps_start(0);
    break;
  case ARDUINO_EVENT_WIFI_SCAN_DONE:
    // Nothing to do - wifiOncePerLoop() picks the results up on the main loop
    debugMsgWfm("Scan complete");
    break;
  case ARDUINO_EVENT_WIFI_READY:
    debugMsgWfm("WiFi ready");
    break;
//  case ARDUINO_EVENT_WIFI_AP_STACONNECTED:
//    debugMsgWfm("AP_STA Connected to station");
//    break;
//  case ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED:
//    debugMsgWfm("AP_STA Connected to station");
//    debugMsgWfm("IP Address: " + WiFi.localIP().toString());
//    break;
//  case ARDUINO_EVENT_WIFI_AP_STOP:
//    debugMsgWfm("AP stop");
//    break;
  default:
    debugMsgWfm("Wifi event (not mapped): " + String(event));
    break;
  }
}

// ************************************************************
// Set up the WiFi for normal use
// ************************************************************
void WiFiManager_::setUpWiFi() {
  WiFi.onEvent(WiFiEvent);

  String mac = String(WiFi.macAddress());
  mac.replace(":","");
  uniqHostname = "ESP32-"+mac.substring(6);

  debugMsgWfm("Unique hostname: " + uniqHostname);
  WiFi.setHostname(uniqHostname.c_str());
}

// ************************************************************
// Process the results of the SSID scan
// ************************************************************
void WiFiManager_::startScanWiFiNetworks() {
  // One scan at a time. scanNetworks() throws the previous results away
  // before it starts, so restarting while one is in flight means never
  // collecting any.
  if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) {
    debugMsgWfm("Scan already running - leaving it alone");
    return;
  }

  debugMsgWfm("Start wifi scan");
  menuSystem.showFlashMessage("Scanning...");

  // Quieten the station side first. esp_wifi_scan_start() refuses while the
  // station is still associating or retrying, which is exactly the state the
  // portal leaves it in - and why a scan asked for from the portal page failed
  // while the same scan from the menu worked. disconnect() defaults to leaving
  // the radio on and only touches the station interface, so the soft AP keeps
  // running and portal clients stay connected.
  WiFi.mode(WIFI_AP_STA);
  WiFi.disconnect();
  delay(500);

  // -1 (RUNNING) means it started, -2 (FAILED) means esp_wifi_scan_start()
  // refused and no results will ever arrive
  int16_t started = WiFi.scanNetworks(true);
  debugMsgWfm("scanNetworks returned " + String(started));
  if (started == WIFI_SCAN_FAILED) {
    debugMsgWfm("Scan would not start");
    menuSystem.showFlashMessage("Scan failed");
    return;
  }

  // Whatever is in the driver now is on its way out - take the next results
  _scanResultsTaken = false;
}

// ************************************************************
// Ask for a scan from another task
//
// startScanWiFiNetworks() changes WiFi mode and blocks for half a second, which
// must not happen on the web server task - it would stall every other request.
// The setup portal calls this instead and the main loop starts the scan.
// ************************************************************
void WiFiManager_::requestScanWiFiNetworks() {
  _scanRequested = true;
}

// ************************************************************
// Main loop hook - start any scan the web server asked for
// ************************************************************
void WiFiManager_::wifiOncePerLoop() {
  if (_scanRequested) {
    _scanRequested = false;
    startScanWiFiNetworks();
  }

  // Take the results whenever the driver has some we have not seen. A count of
  // zero or more means a scan finished; anything negative means one is running
  // or there are none, which re-arms us for the next lot.
  //
  // This asks the driver what it has rather than tracking the scan ourselves:
  // no flags to get stuck, no timing assumptions, and a transient reading
  // right after a start simply re-arms instead of throwing the scan away.
  //
  // It runs here and not in the WiFi event handler because
  // processScanResults() rebuilds the WiFi menu, which must not be freed and
  // rebuilt on the event task while the main loop is drawing it.
  if (WiFi.scanComplete() >= 0) {
    if (!_scanResultsTaken) {
      _scanResultsTaken = true;
      processScanResults();
    }
  } else {
    _scanResultsTaken = false;
  }

  updateAcquisition();
}

// ************************************************************
// Start the no-network acquisition cycle
//
// The radio is no use without a network, so rather than sitting on a status
// screen that says "no WiFi" it goes looking for one: a WPS window, then the
// setup portal, repeating until something answers. graceSecs holds the cycle
// off for a while first, to let a saved network connect in peace.
// ************************************************************
void WiFiManager_::armAcquisition(unsigned long graceSecs) {
  if (WiFi.isConnected()) {
    return;
  }
  debugMsgWfm("WiFi acquisition armed, grace " + String(graceSecs) + "s");
  _acqPhase    = WIFI_ACQ_ARMED;
  _acqPhaseEnd = millis() + graceSecs * 1000UL;
}

// ************************************************************
// Leave the acquisition cycle, shutting down whatever it was running
// ************************************************************
void WiFiManager_::stopAcquisition() {
  if (_acqPhase == WIFI_ACQ_OFF) {
    return;
  }
  debugMsgWfm("WiFi acquisition stopped");
  if (_acqPhase == WIFI_ACQ_WPS) {
    esp_wifi_wps_disable();
  } else if (_acqPhase == WIFI_ACQ_PORTAL) {
    closeAccessPortal();
  }
  _acqPhase      = WIFI_ACQ_OFF;
  _portalEngaged = false;
}

bool WiFiManager_::isAcquiring() {
  return _acqPhase == WIFI_ACQ_WPS || _acqPhase == WIFI_ACQ_PORTAL;
}

WiFiAcqPhase WiFiManager_::acquisitionPhase() {
  return _acqPhase;
}

// ************************************************************
// Somebody has the portal page open
//
// Called from the web server task every time the captive page is served. While
// the portal is being used the acquisition cycle holds still - moving on to a
// WPS window would drop the AP out from under whoever is typing their
// password into it.
// ************************************************************
void WiFiManager_::portalEngaged() {
  if (_acqPhase == WIFI_ACQ_PORTAL && !_portalEngaged) {
    debugMsgWfm("Portal in use - holding");
    _portalEngaged = true;
  }
}

bool WiFiManager_::isPortalEngaged() {
  return _portalEngaged;
}

// ************************************************************
// Seconds left in the current phase, rounded up so the countdown ends at 0
// ************************************************************
unsigned int WiFiManager_::acquisitionSecsLeft() {
  long remaining = (long)(_acqPhaseEnd - millis());
  if (remaining < 0) {
    remaining = 0;
  }
  return (unsigned int)((remaining + 999) / 1000);
}

// ************************************************************
// Switch the acquisition cycle to its next phase
// ************************************************************
void WiFiManager_::beginAcqPhase(WiFiAcqPhase phase) {
  // Shut down the phase we are leaving before starting the next one - WPS and
  // the soft AP cannot both own the radio
  if (_acqPhase == WIFI_ACQ_WPS) {
    esp_wifi_wps_disable();
  } else if (_acqPhase == WIFI_ACQ_PORTAL) {
    closeAccessPortal();
  }

  _acqPhase      = phase;
  _portalEngaged = false;

  if (phase == WIFI_ACQ_WPS) {
    _acqPhaseEnd = millis() + WIFI_WPS_PHASE_SECS * 1000UL;
    debugMsgWfm("Acquisition: WPS window for " + String(WIFI_WPS_PHASE_SECS) + "s");
    connectWithWPS();
  } else {
    _acqPhaseEnd = millis() + WIFI_PORTAL_PHASE_SECS * 1000UL;
    debugMsgWfm("Acquisition: portal open for " + String(WIFI_PORTAL_PHASE_SECS) + "s");
    openAccessPortal();
  }
}

// ************************************************************
// Main loop hook - run the acquisition cycle
// ************************************************************
void WiFiManager_::updateAcquisition() {
  if (_acqPhase == WIFI_ACQ_OFF) {
    return;
  }

  // Anything that gets us on air ends the cycle
  if (WiFi.isConnected()) {
    stopAcquisition();
    return;
  }

  // Somebody is working through the portal - let them finish
  if (_acqPhase == WIFI_ACQ_PORTAL && _portalEngaged) {
    return;
  }

  // Still time left in this phase
  if ((long)(millis() - _acqPhaseEnd) < 0) {
    return;
  }

  // The grace period expired without a connection, or a phase ran its course.
  // WPS first - it needs no interaction beyond a button press on the router.
  beginAcqPhase(_acqPhase == WIFI_ACQ_WPS ? WIFI_ACQ_PORTAL : WIFI_ACQ_WPS);
}

// ************************************************************
// Escape a string for inclusion in JSON
//
// SSIDs are arbitrary bytes and may hold quotes or backslashes, either of which
// would break the network list the setup portal parses.
// ************************************************************
static String jsonEscape(const String &in) {
  String out;
  out.reserve(in.length() + 2);
  for (unsigned int i = 0; i < in.length(); i++) {
    char c = in.charAt(i);
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if ((unsigned char)c >= 0x20) {
      out += c;
    }
  }
  return out;
}

// ************************************************************
// Process the results of the SSID scan
// ************************************************************
void WiFiManager_::processScanResults() {
  int n = WiFi.scanComplete();
  if (n <= 0) {
    // 0 = nothing heard, negative = still running or the scan failed
    debugMsgWfm(n == 0 ? "no networks found"
                       : "scan did not complete (scanComplete=" + String(n) + ")");
    menuSystem.showFlashMessage(n == 0 ? "No networks found" : "Scan failed");
    lastWiFiScan = "[]";
  } else {
    debugMsgWfm("");
    debugMsgWfm(String(n) + " networks found");
    menuSystem.showFlashMessage(("Found " + String(n) + " networks").c_str());

    // Build the list the setup portal reads from /api/getWiFiNetworks. One
    // network often answers on several channels or through repeaters, so an
    // SSID already listed is skipped, and the list is capped - a crowded
    // location would otherwise build a long string on the heap.
    String list = "[";
    int listed = 0;
    for (int i = 0; i < n && listed < MAX_PORTAL_SSIDS; i++) {
      String ssid = WiFi.SSID(i);
      if (ssid.length() == 0) {
        continue;  // hidden network - nothing to show or type
      }
      // The quotes are part of the comparison, so "Home" does not match
      // inside "Home Office"
      String entry = "\"" + jsonEscape(ssid) + "\"";
      if (list.indexOf(entry) >= 0) {
        continue;
      }
      if (listed > 0) {
        list += ',';
      }
      list += entry;
      listed++;

      #ifdef WFM_EXTENDED_DEBUG
      debugMsgWfm(String(i) + " : " + ssid + " (" + WiFi.RSSI(i) + ")"
                  + (WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? " *" : ""));
      #endif
    }
    list += ']';
    lastWiFiScan = list;

    #ifdef WFM_EXTENDED_DEBUG
    debugMsgWfm("Returning network list: " + lastWiFiScan);
    #endif
  }

  // The scan results stay allocated - the WiFi menu reads them by index as it
  // is drawn, so they must not be freed here.
  buildWifiMenuDynamic();
}


// ************************************************************
// Get the number of SSIDs we found so far
// ************************************************************
int WiFiManager_::getLastScanResultCount() {
  return WiFi.scanComplete();
}

// ************************************************************
// Get the nth entry in the SSID list
// ************************************************************
String WiFiManager_::getLastScanResultSSID(int index) {
  return String(WiFi.SSID(index));
}

// ************************************************************
// Start up Smart Config - fire and forget
// http://www.iotsharing.com/2017/05/how-to-use-smartconfig-on-esp32.html
// ************************************************************
void WiFiManager_::startSmartConfig() {
  menuSystem.showFlashMessage("SmartConfig started");
  WiFi.disconnect();
  delay(500);

  WiFi.mode(WIFI_AP_STA);
  WiFi.beginSmartConfig();
}

// ************************************************************
// Reconnect to the last registered SSID
// ************************************************************
void WiFiManager_::connectToLastAP() {
  if(wifiCredentialsReceived()) {
    debugMsgWfm("Trying to reconnect to last known AP: " + String(cc->WiFiSSID) + ":" + String(cc->WiFiPassword));
    menuSystem.showFlashMessage(("Reconnecting to " + cc->WiFiSSID).c_str());
    wifiBeginWithCredentials();
  }
}

// ************************************************************
// Kick off WPS connect - fire and forget
// ************************************************************
bool WiFiManager_::connectWithWPS() {
  // Autoreconnect is needed for WPS!
  doAutoReconnect = true;

  if (WiFi.status() != WL_CONNECTED) {
    debugMsgWfm("Connect using WPS");
    debugMsgWfm("Press the WPS button on your router now.");
    menuSystem.showFlashMessage("Press WPS button");

    WiFi.mode(WIFI_STA);
    delay(1000);
      
    wpsInitConfig();

    esp_err_t retCodeEnable = esp_wifi_wps_enable(&wps_config);
    debugMsgWfm("WPS Enable Result: " + String(retCodeEnable));

    esp_err_t retCodeStart = esp_wifi_wps_start(0);
    debugMsgWfm("WPS Start Result: " + String(retCodeStart));

    return (retCodeEnable == 0 && retCodeStart == 0);
  } else {
    debugMsgWfm("Already connected, won't do WPS");
    return false;
  }
}

// ************************************************************
// Start up AP mode
// ************************************************************
void WiFiManager_::openAccessPortal() {
  // Captive portal
  if (WiFi.status() != WL_CONNECTED) {
    debugMsgWfm("");
    debugMsgWfm("Portal mode");

    // There is nothing to reconnect to while the portal is open, and a station
    // retrying in the background stops any scan from starting. The WPS phase
    // arms this flag, so the portal phase has to put it back.
    doAutoReconnect = false;

    WiFi.disconnect();
    delay(100);
    WiFi.mode(WIFI_AP_STA);
    delay(100);
    debugMsgWfm("Setting soft-AP configuration ... ");
    WiFi.softAP(uniqHostname.c_str());
    delay(100);
    debugMsgWfm("Soft-AP IP address: " + WiFi.softAPIP().toString());
    menuSystem.showFlashMessage(("Portal: " + WiFi.softAPIP().toString()).c_str());
    _isOpenAP = true;

    // Scan once the AP is up. This used to run first, which meant the mode
    // change and softAP() above tore down a scan that had only just begun, so
    // the portal always opened with an empty network list.
    startScanWiFiNetworks();
  } else {
    menuSystem.showFlashMessage(("Already on " + WiFi.SSID()).c_str());
  }
}

// ************************************************************
// Shut the captive portal down again
//
// The acquisition cycle opens and closes the portal repeatedly, so the soft AP,
// the DNS responder and the open-AP flag all have to be put back.
// ************************************************************
void WiFiManager_::closeAccessPortal() {
  if (!_isOpenAP) {
    return;
  }
  debugMsgWfm("Closing portal");

  // Clear the flag first: manageDNSInOpenAP() runs from the main loop and must
  // not reach a DNS server that is on its way out
  _isOpenAP = false;
  if (dnsServer) {
    stopDNSD();
  }
  WiFi.softAPdisconnect(true);
}

// ************************************************************
// Start up mDNS
// ************************************************************
void WiFiManager_::startMDNS() {
  // The MDNS host name does not seem to work at the moment - it is being set by OTA
  if(!MDNS.begin(uniqHostname.c_str())) {
      debugMsgWfm("Error starting mDNS");
      return;
  }

  MDNS.addService("http", "tcp", 80);
}

// ************************************************************
// Start up DNS for captive portal capture
// ************************************************************
void WiFiManager_::startDNSD() {
  dnsServer.reset(new DNSServer());

  /* Setup the DNS server redirecting all the domains to the apIP */
  dnsServer->setErrorReplyCode(DNSReplyCode::NoError);
  debugMsgWfm("dns server started with ip: " + WiFi.softAPIP().toString());
  dnsServer->start(DNS_PORT, F("*"), WiFi.softAPIP());
}

// ************************************************************
// Stop DNS for captive portal capture
// ************************************************************
void WiFiManager_::stopDNSD() {
  dnsServer->stop();
  dnsServer.reset();
}

// ************************************************************
// Reular update to allow DNS process to be managed while in
// Captive Portal mode
// ************************************************************
void WiFiManager_::manageDNSInOpenAP() {
  // The AP flag is set as soon as the soft AP is asked for, but the DNS server
  // is only created when the AP_START event lands, so the two are briefly out
  // of step
  if (_isOpenAP && dnsServer) {
    dnsServer->processNextRequest();
  }
}

// ************************************************************
// Start up the web server for normal use
// ************************************************************
void WiFiManager_::startWiFiServices() {
  if (WiFi.isConnected()) {
    // -------------------------------------------------------------------------

    debugMsgWfm("Start up WebServer" );
    webManager.begin();

    // -------------------------------------------------------------------------
    
    debugMsgWfm("Start up OTA");
    webManager.startOTA();

    // -------------------------------------------------------------------------
    
    debugMsgWfm("Start up mDNS on http://" + String(WiFi.getHostname()) + ".local");
    startMDNS();
  } else {
    debugMsgWfm("No WiFi, skipping web services startup");
  }
}

// ************************************************************
// Start the web server with Access Portal set up
// ************************************************************
void WiFiManager_::startWiFiServicesPortal() {
  debugMsgWfm("Start up WebServer for Portal services" );

  webManager.beginPortal();
}

// ************************************************************
// Startup th WiFi using the credentials we have
// ************************************************************
void WiFiManager_::wifiBeginWithCredentials() {
  WiFi.disconnect();
  delay(1000);
  WiFi.mode(WIFI_MODE_STA);
  delay(1000);
  WiFi.begin(cc->WiFiSSID.c_str(), cc->WiFiPassword.c_str());
}

// ************************************************************
// Save the credentials to SPIFFS if they are valid
// ************************************************************
void WiFiManager_::saveWiFiCredentials(String newWiFiSSID, String newWiFiPassword) {
  if ((cc->WiFiSSID != newWiFiSSID || 
      cc->WiFiPassword != newWiFiPassword) && 
      newWiFiSSID.length() > 0 &&
      newWiFiPassword.length() > 0) {
    debugMsgWfm("Updating stored WiFi credentials");
    cc->WiFiSSID = newWiFiSSID;
    cc->WiFiPassword = newWiFiPassword;
    cc->WifiOnAtStart = true;
    spiffsStorage.saveConfigToSpiffs();
    debugMsgWfm("Saved WiFi credentials");
  } else {
    debugMsgWfm("No changes to WiFi credentials saved");
  }
}

// ************************************************************
// Undock from the WiFi mothership
// ************************************************************
void WiFiManager_::disconnectWiFi() {
  WiFi.disconnect();
}

// ************************************************************
// Clear down credentials
// ************************************************************
void WiFiManager_::resetWiFiCredentials() {
  cc->WiFiSSID = "";
  cc->WiFiPassword = "";
  cc->WifiOnAtStart = false;
  spiffsStorage.saveConfigToSpiffs();
}

// ************************************************************
// Return true if we have received and stored some credentials
// ************************************************************
bool WiFiManager_::wifiCredentialsReceived() {
  return (cc->WiFiSSID.length() > 0 && cc->WiFiPassword.length() > 0);
}

// ************************************************************
// Library internal singleton wiring
// ************************************************************
WiFiManager_ &WiFiManager_::getInstance() {
  static WiFiManager_ instance;
  return instance;
}

WiFiManager_ &wifiManager = wifiManager.getInstance();