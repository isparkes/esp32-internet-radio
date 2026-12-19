// ************************************************************
// ESP32 Internet Radio
//
// Copyright (c) 2025-2026 Ian Sparkes. All rights reserved.
// Non-commercial use with attribution - see LICENSE at the repository root.
// Links against third-party components distributed under their own licenses,
// some of them GPL-3.0; see clause 6 of LICENSE.
// ************************************************************

#include "WebManager.h"
#include <ArduinoOTA.h>
#include <Update.h>

// ************************************************************
// Open up the normal page handlers
// ************************************************************
void WebManager_::begin() {
  debugMsgWbm("Setting up server endpoints");
  server.reset();
  server.serveStatic("/", SPIFFS, "/web/").setDefaultFile("index.html");

  // Summary and diagnostics
  server.on("/api/getSummary", HTTP_GET, getSummaryDataHandler);
  server.on("/api/getDiags", HTTP_GET, getDiagsDataHandler);

 // Configure options
  server.on("/api/getConfig", HTTP_GET, getConfigDataHandler);
  server.on("/api/postConfig", HTTP_POST, postConfigDataHandler);

  // wifi credentials
  server.on("/api/postWiFiCredentials", HTTP_POST, postWiFiCredentialsHandler);
  server.on("/api/credentials", HTTP_GET, getCredentialsHandler);

  // Utilities
  server.on("/utils/resetwifi", HTTP_GET, resetWifiHandler);
  server.on("/utils/scanI2C", HTTP_GET, getI2CScanHandler);
  server.on("/utils/scanSPIFFS", HTTP_GET, getSPIFFSScanHandler);
  server.on("/utils/saveStats", HTTP_GET, saveStatsHandler);
  server.on("/utils/resetoptions", HTTP_GET, [] (AsyncWebServerRequest *request) {
    resetOptions();
        request->redirect("/utility.html");;
    });
  server.on("/utils/resetall", HTTP_GET, [] (AsyncWebServerRequest *request) {
    resetAll();
        request->redirect("/utility.html");;
    });
  server.on("/utils/restart", HTTP_GET, restartHandler);

  // OTA web update
  server.on("/update", HTTP_GET, [](AsyncWebServerRequest *request) {
    sendSpiffsPage(request, "/web/update.html", "text/html");
  });
  server.on("/update", HTTP_POST,
    [](AsyncWebServerRequest *request) {
      bool ok = !Update.hasError();
      AsyncWebServerResponse *resp = request->beginResponse(200, "text/plain", ok ? "OK" : "FAIL");
      resp->addHeader("Connection", "close");
      request->send(resp);
      if (ok) {
        delay(100);
        ESP.restart();
      }
    },
    [](AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) {
      if (!index) {
        debugMsgWbm("OTA upload start: " + filename);
        if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
          debugMsgWbm("OTA begin failed");
        }
      }
      if (Update.write(data, len) != len) {
        debugMsgWbm("OTA write error");
      }
      if (final) {
        if (Update.end(true)) {
          debugMsgWbm("OTA upload complete: " + String(index + len) + " bytes");
        } else {
          debugMsgWbm("OTA end failed");
        }
      }
    }
  );

  // OTA filesystem update
  server.on("/updatefs", HTTP_POST,
    [](AsyncWebServerRequest *request) {
      bool ok = !Update.hasError();
      AsyncWebServerResponse *resp = request->beginResponse(200, "text/plain", ok ? "OK" : "FAIL");
      resp->addHeader("Connection", "close");
      request->send(resp);
      if (ok) {
        delay(100);
        ESP.restart();
      }
    },
    [](AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) {
      if (!index) {
        debugMsgWbm("OTA FS upload start: " + filename);
        if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_SPIFFS)) {
          debugMsgWbm("OTA FS begin failed");
        }
      }
      if (Update.write(data, len) != len) {
        debugMsgWbm("OTA FS write error");
      }
      if (final) {
        if (Update.end(true)) {
          debugMsgWbm("OTA FS upload complete: " + String(index + len) + " bytes");
        } else {
          debugMsgWbm("OTA FS end failed");
        }
      }
    }
  );

  // Radio web interface
  server.on("/radio", HTTP_GET, radioPageHandler);
  server.on("/api/stations/delete", HTTP_POST, deleteStationHandler);
  server.on("/api/stations", HTTP_GET, getStationsHandler);
  server.on("/api/stations", HTTP_POST, postStationHandler);
  server.on("/api/status", HTTP_GET, getStatusHandler);
  server.on("/api/play", HTTP_POST, postPlayHandler);
  server.on("/api/stop", HTTP_POST, postStopHandler);
  server.on("/api/volume", HTTP_POST, postVolumeHandler);

  server.onNotFound([](AsyncWebServerRequest *request){
      request->send(404, "text/plain", "The content you are looking for was not found.");
  });

  debugMsgWbm("Start up web server");

  server.begin();
}

// ************************************************************
// Handler for the captive page
// ************************************************************
class CaptiveRequestHandler : public AsyncWebHandler {
public:
  CaptiveRequestHandler() {}
  virtual ~CaptiveRequestHandler() {}

  // Must match AsyncWebHandler::canHandle() exactly - it is declared const in
  // the base class, so dropping the const here makes this an unrelated
  // overload that the server never calls, and every request 404s. "override"
  // turns that into a compile error rather than a silent captive portal.
  bool canHandle(AsyncWebServerRequest *request) const override {
//    debugMsgWbm("Handling URL: " + request->url());
    if (request->url().startsWith("/api/")) return false;
    if (request->url().startsWith("/utils/")) return false;
    return true;
  }

  void handleRequest(AsyncWebServerRequest *request) override {
    debugMsgWbm("Sending captive page");

    // Somebody is at the portal - hold the acquisition cycle where it is so
    // the AP does not disappear mid-typing
    wifiManager.portalEngaged();

    sendSpiffsPage(request, "/web/portal.html", "text/html");
  }
};

// ************************************************************
// Open up the Portal Page
// ************************************************************
void WebManager_::beginPortal() {
  debugMsgWbm("Setting up server endpoints for Portal");
  server.reset();

  // serve the captive page
  server.addHandler(new CaptiveRequestHandler()).setFilter(ON_AP_FILTER);

  // wifi credentials
  server.on("/api/postWiFiCredentials", HTTP_POST, postWiFiCredentialsHandler);
  server.on("/api/credentials", HTTP_GET, getCredentialsHandler);
  server.on("/api/getWiFiNetworks", HTTP_GET, getWiFiNetworksHandler);

  // Utilities
  server.on("/utils/resetwifi", HTTP_GET, resetWifiHandler);
  server.on("/utils/scanI2C", HTTP_GET, getI2CScanHandler);
  server.on("/utils/scanSPIFFS", HTTP_GET, getSPIFFSScanHandler);
  server.on("/utils/saveStats", HTTP_GET, saveStatsHandler);

  // All your DNS requests are belong to us
  wifiManager.startDNSD();

  debugMsgWbm("Start up web server");

  server.begin();
}

// ************************************************************
// Start the OTA service
// ************************************************************
void WebManager_::startOTA() {
  ArduinoOTA.setHostname(uniqHostname.c_str());

  // An OTA upload blocks inside ArduinoOTA.handle() for the whole transfer,
  // which is far longer than WDT_TIMEOUT - step out of the watchdog for it.
  ArduinoOTA.onStart([]() {
    debugMsgWbm("OTA update starting");
    disableWatchdog();
  });
  ArduinoOTA.onEnd([]() {
    debugMsgWbm("OTA update complete");
    enableWatchdog();
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    debugMsgWbm("OTA progress: " + String(progress * 100 / total) + "%");
  });
  ArduinoOTA.onError([](ota_error_t error) {
    debugMsgWbm("OTA error: " + String(error));
    enableWatchdog();
  });

  ArduinoOTA.begin();
  debugMsgWbm("OTA ready on " + uniqHostname);
}

// ************************************************************
// Service OTA requests - call from main loop
// ************************************************************
void WebManager_::handleOTA() {
  ArduinoOTA.handle();
}

// ************************************************************
// Get singleton instance
// ************************************************************
WebManager_ &WebManager_::getInstance() {
  static WebManager_ instance;
  return instance;
}

WebManager_ &webManager = webManager.getInstance();