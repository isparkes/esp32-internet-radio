// ************************************************************
// ESP32 Internet Radio
//
// Copyright (c) 2025-2026 Ian Sparkes. All rights reserved.
// Non-commercial use with attribution - see LICENSE at the repository root.
// Links against third-party components distributed under their own licenses,
// some of them GPL-3.0; see clause 6 of LICENSE.
// ************************************************************

#include "utilities.h"
#include "RadioOutputManager.h"
#include <esp_ota_ops.h>

// --------------------------------------------------------------------------------------------------------
// ----------------------------------------  Utility functions  -------------------------------------------
// --------------------------------------------------------------------------------------------------------

// ************************************************************
// Size of the running sketch
//
// ESP.getSketchSize() runs esp_image_verify() over the whole app image - a
// SHA-256 of ~1.3 MB read through the bootloader's flash mapping. That takes
// hundreds of milliseconds and must not be called repeatedly while audio is
// streaming. The figure cannot change while we are running, so measure it once
// (priming it at boot, before the decoder starts) and hand out the cached value.
// ************************************************************
uint32_t getSketchSizeCached() {
  static uint32_t sketchSize = 0;
  if (sketchSize == 0) {
    sketchSize = ESP.getSketchSize();
  }
  return sketchSize;
}

// ************************************************************
// Size of the app partition we booted from - what the sketch has to fit in
// ************************************************************
uint32_t getAppPartitionSize() {
  const esp_partition_t *running = esp_ota_get_running_partition();
  return running ? running->size : 0;
}

// ************************************************************
// Format a duration into an output string
// ************************************************************
String secsToReadableString (long secsValue) {
  long upDays = secsValue / 86400;
  long upHours = (secsValue - (upDays * 86400)) / 3600;
  long upMins = (secsValue - (upDays * 86400) - (upHours * 3600)) / 60;
  secsValue = secsValue - (upDays * 86400) - (upHours * 3600) - (upMins * 60);
  String uptimeString = "";
  if (upDays > 0) {
    uptimeString += upDays; 
    uptimeString += " d ";
  }
  if (upHours > 0) {
    uptimeString += upHours;
    uptimeString += " h "; 
  }
  if (upMins > 0) {
    uptimeString += upMins; 
    uptimeString += " m ";
  }
  if (secsValue > 0) {
    uptimeString += secsValue; 
    uptimeString += " s";
  }
  if (uptimeString == "") {
    uptimeString = "0 s";
  }

  return uptimeString;
}

// ************************************************************
// Reset settings to factory defaults
// ************************************************************
void resetOptions() {
  cc->WifiOnAtStart = true;
  cc->oledBlankMins = DEFAULT_OLED_BLANK_MINS;
  cc->audioBalance = DEFAULT_AUDIO_BALANCE;
  cc->volume = DEFAULT_VOLUME;
  cc->selectedStation = DEFAULT_STATION;
  cc->playOnStart = DEFAULT_PLAY_ON_START;
  cc->WiFiSSID = "";
  cc->WiFiPassword = "";
  spiffsStorage.saveConfigToSpiffs();
}

//**********************************************************************************
//**********************************************************************************
//*                                  Web Handlers                                  *
//**********************************************************************************
//**********************************************************************************

// ************************************************************
// Debug server args
// ************************************************************
#ifdef DEBUG
void dumpArgs(AsyncWebServerRequest *request) {
  int headers = request->headers();
  int i;
  for(i=0;i<headers;i++){
    const AsyncWebHeader* h = request->getHeader(i);
    String message = "HEADER[" + h->name() + ":" + h->value();
    debugMsgUtl(message);
  }

  if (request->hasArg("body")) {
    debugMsgUtl("Body found arg");
  }
  if (request->hasParam("body")) {
    debugMsgUtl("Body found param");
  }
  int args = request->args();
  for(int i=0;i<args;i++){
    String message = "ARG[" + request->argName(i) + "]: " + request->arg(i); 
    debugMsgUtl(message);
  }  
}
#endif


// ************************************************************
// Main page handler
// ************************************************************
void mainHandler(AsyncWebServerRequest *request) {
	debugMsgUtl("Got Main Handler request");
	request->send(SPIFFS, "/web/index.html");
}

// ************************************************************
// Command to save current stats
// ************************************************************
void saveStatsHandler(AsyncWebServerRequest *request) {
  debugMsgUtl("Got save stats request");

  spiffsStorage.saveStatsToSpiffs();
  
  request->send(200, "text/json", "{\"status\": \"Stats saved\"}");
}

// ************************************************************
// Summary page
// ************************************************************
void getSummaryDataHandler(AsyncWebServerRequest *request) {
  debugMsgUtl("Got api summary GET request");
  
  AsyncResponseStream *response = request->beginResponseStream("application/json");
  DynamicJsonBuffer jsonBuffer;
  JsonObject &root = jsonBuffer.createObject();  

  root["ip"] = WiFi.localIP().toString();
  root["mac"] = WiFi.macAddress();
  root["ssid"] = WiFi.SSID();
  String clockUrl = "http://" + String(WiFi.getHostname()) + ".local";
  clockUrl.toLowerCase();
  root["clockurl"] = clockUrl;
  root["version"] = SOFTWARE_VERSION;

  root.printTo(*response);

  request->send(response);
}

// ************************************************************
// Config page
// ************************************************************
void getConfigDataHandler(AsyncWebServerRequest *request) {
  debugMsgUtl("Got api config GET request");
  
  AsyncResponseStream *response = request->beginResponseStream("application/json");
  DynamicJsonBuffer jsonBuffer;
  JsonObject &root = jsonBuffer.createObject();

  root["WifiOnAtStart"] = cc->WifiOnAtStart;

  root.printTo(*response);
  request->send(response);
}

// ************************************************************
// Check if a key is present in the JSON
// ************************************************************
bool elementPresent(JsonObject& json, const char* key) {
  if (json.containsKey(key)) {
    debugMsgUtl(String(key) + " is present");
    return true;
  } else {
    return false;
  }
}

// ************************************************************
// Check if a key is present in the JSON, update the value
// ************************************************************
void compareAndUpdateByte(JsonObject& json, const char* key, byte* variable) {
  if (json.containsKey(key)) {
    byte newVal = json[key];
    if (*variable != newVal) {
      debugMsgUtl(String(key) + " old: " + String(*variable));
      *variable = newVal;
      debugMsgUtl(String(key) + " new: " + String(*variable));
    }
  }
}

// ------------------------------------------------------------

void compareAndUpdateInt(JsonObject& json, const char* key, int* variable) {
  if (json.containsKey(key)) {
    int newVal = json[key];
    if (*variable != newVal) {
      debugMsgUtl(String(key) + " old: " + String(*variable));
      *variable = newVal;
      debugMsgUtl(String(key) + " new: " + String(*variable));
    }
  }
}

// ------------------------------------------------------------

void compareAndUpdateBool(JsonObject& json, const char* key, bool* variable) {
  if (json.containsKey(key)) {
    bool newVal = json[key].as<bool>();
    if (*variable != newVal) {
      debugMsgUtl(String(key) + " old: " + String(*variable));
      *variable = newVal;
      debugMsgUtl(String(key) + " new: " + String(*variable));
    }
  }
}

// ------------------------------------------------------------

void compareAndUpdateString(JsonObject& json, const char* key, String* variable) {
  if (json.containsKey(key)) {
    String newVal = json[key];
    if (*variable != newVal) {
      debugMsgUtl(String(key) + " old: " + String(*variable));
      *variable = newVal;
      debugMsgUtl(String(key) + " new: " + String(*variable));
    }
  }
}

// ************************************************************
// See if a key exists
// ************************************************************
bool checkPresence(JsonObject& json, const char* key) {
  return  json.containsKey(key);
}

// ************************************************************
// Process the post for changing the config
// ************************************************************
void postConfigDataHandler(AsyncWebServerRequest *request) {
  debugMsgUtl("Got api config POST request");

  // dumpArgs(request);

  DynamicJsonBuffer jsonBuffer;
  JsonObject& json = jsonBuffer.parse(String(request->arg("body")));

  if (json.success()) {

    // ------------------------------------------------------------

    compareAndUpdateBool  (json, "WifiOnAtStart",&cc->WifiOnAtStart);

    // ------------------------------------------------------------

    spiffsStorage.saveConfigToSpiffs();
    debugMsgUtl("Saved new config");
  } else {
    debugMsgUtl("Json parse failure: " + String(request->arg("body")));
  }

  // Return the updated values
  getConfigDataHandler(request);
}

// ************************************************************
// Diags page
// ************************************************************
void getDiagsDataHandler(AsyncWebServerRequest *request) {
  debugMsgUtl("Got api diagnostics GET request");
  
  AsyncResponseStream *response = request->beginResponseStream("application/json");
  DynamicJsonBuffer jsonBuffer;
  JsonObject &root = jsonBuffer.createObject();  

  const char compile_date[] = __DATE__ " " __TIME__;
  // Total uptime for the life of the unit
  root["uptime"] = secsToReadableString(cs->uptimeMins * 60);

  // Total time the radio has spent playing
  root["playtime"] = secsToReadableString(cs->playtimeMins * 60);

  root["heap"] = ESP.getFreeHeap();
  root["freesketch"] = ESP.getFreeSketchSpace();
  root["sketchsize"] = getSketchSizeCached();
  root["flashsize"] = ESP.getFlashChipSize();
  root["compiledate"] = String(compile_date);
  root["cpufreq"] = ESP.getCpuFreqMHz();
  root["sdkversion"] = ESP.getSdkVersion();
  root["sketchmd5"] = ESP.getSketchMD5();

  // Time since last reboot
  root["runtime"] = secsToReadableString(nowMillis/1000);
  root["cyclecount"] = ESP.getCycleCount();
  root["psramsize"] = ESP.getPsramSize();
  root["freepsram"] = ESP.getFreePsram();
  root["minfreepsram"] = ESP.getMinFreePsram();
  root["minfreeheap"] = ESP.getMinFreeHeap();
  root["resetreason"] = String(rtc_get_reset_reason(0)) + "/" + String(rtc_get_reset_reason(1));

  debugMsgUtl("Start partition recovery");
  String partitionStr = "Name,type,subtype,offset,length;";
  esp_partition_iterator_t iter = esp_partition_find(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, NULL);
  while (iter != nullptr)
  {
    const esp_partition_t *partition = esp_partition_get(iter);
    char buffer[60];
    sprintf(buffer, "%s,app,%d,0x%x,0x%x,(%d);", partition->label, partition->subtype, partition->address, partition->size, partition->size);
    partitionStr = partitionStr + String(buffer);
    iter = esp_partition_next(iter);
  }
  
  esp_partition_iterator_release(iter);
  iter = esp_partition_find(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, NULL);
  while (iter != nullptr)
  {
    const esp_partition_t *partition = esp_partition_get(iter);
    char buffer[60];
    sprintf(buffer, "%s,data,%d,0x%x,0x%x,(%d);", partition->label, partition->subtype, partition->address, partition->size, partition->size);
    partitionStr = partitionStr + String(buffer);
    iter = esp_partition_next(iter);
  }
  
  esp_partition_iterator_release(iter);
  debugMsgUtl("End partition recovery");
  
  #ifdef DIGIT_DIAGNOSTICS
  root["diagsMode"] = cc->diagsMode;
  #endif

  String featureString = "";
  #ifdef DEBUG
  featureString += "DEB ";
  #endif

  // Reported from the flag that actually selected the driver, so the
  // diagnostics cannot disagree with the panel that was built in.
  #ifdef MENU_DISPLAY_SSD1306
  featureString += "SSD1306 ";
  #endif

  #ifdef MENU_DISPLAY_SH1106
  featureString += "SH1106 ";
  #endif

  root["features"] = featureString;

  root["partitions"] = partitionStr;

  root.printTo(*response);
  request->send(response);
}

// ************************************************************
// WiFi
// ************************************************************
void getCredentialsHandler(AsyncWebServerRequest *request) {
  debugMsgUtl("Got api wifi credentials request");
  
//  #ifdef DEBUG
//  dumpArgs(request);
//  #endif

  if (WiFi.isConnected()) {
    AsyncWebServerResponse* response = request->beginResponse(200, "text/json", "{\"connected\": \"true\", \"SSID\": \"" + WiFi.SSID() + "\"}");
    request->send(response);        
  } else {
    AsyncWebServerResponse* response = request->beginResponse(200, "text/json", "{\"connected\": \"false\"}");
    request->send(response);        
  }
}

// ************************************************************
// WiFi Credentials
// ************************************************************
void postWiFiCredentialsHandler(AsyncWebServerRequest *request) {
  debugMsgUtl("Got api wifi credentials POST request");
  
//  #ifdef DEBUG
//  dumpArgs(request);
//  #endif

  String newSSID = "";
  String newPassword = "";

  if (request->hasArg("SSID")) {
    newSSID = request->arg("SSID");
  }
  if (request->hasArg("password")) {
    newPassword = request->arg("password");
  }

  if (newSSID.length() > 0 && newPassword.length() > 0) {
    debugMsgUtl("Setting new WiFi credentials - " + newSSID + ":" + newPassword);

    wifiManager.saveWiFiCredentials(newSSID, newPassword);

    AsyncWebServerResponse* response = request->beginResponse(200, "text/json", "{\"status\": \"Saved " + newSSID + "\"}");
    request->send(response);
  } else {
    AsyncWebServerResponse* response = request->beginResponse(200, "text/json", "{\"status\": \"No changes saved\"}");
    request->send(response);
  }

  // Autorestart
  delay(1000);

  ESP.restart();
}

// ************************************************************
// Return a list of WiFi Networks
// ************************************************************
void getWiFiNetworksHandler(AsyncWebServerRequest *request) {
  debugMsgUtl("Got api wifi networks request");
  
  if (WiFi.isConnected()) {
    AsyncWebServerResponse* response = request->beginResponse(200, "text/json", "{\"connected\": \"true\", \"SSID\": \"" + WiFi.SSID() + "\"}");
    request->send(response);        
    debugMsgUtl("Scan aborted because we are already connected");
  } else {
    // lastWiFiScan is already a JSON array, so it goes in unquoted
    AsyncWebServerResponse* response = request->beginResponse(200, "text/json", "{\"connected\": \"false\", \"SSIDs\": " + lastWiFiScan + "}");
    request->send(response);        
    debugMsgUtl("Scan done");

    // trigger a new scan - the main loop starts it, this is the server task
    wifiManager.requestScanWiFiNetworks();
  }
}

// ************************************************************
// Reset / restart
// ************************************************************
void restartHandler(AsyncWebServerRequest *request) {
  debugMsgUtl("Got api restart request");
  
  AsyncWebServerResponse* response = request->beginResponse(200, "text/json", "{\"status\": \"Restart in 1s\"}");
  request->send(response);

  // preserve the uptime over restarts, especially after OTA
  spiffsStorage.saveStatsToSpiffs();

  delay(1000);
  ESP.restart();
}

// ************************************************************
// Web Handler for reset WiFi
// ************************************************************
void resetWifiHandler(AsyncWebServerRequest *request) {
  resetWiFi();
  request->send(200, "text/json", "{\"status\": \"WiFi was reset\"}");
}

// ************************************************************
// Reset the WiFi credentials we have stored
// ************************************************************
void resetWiFi() {
  debugMsgUtl("Got utils RESET request");
  WiFi.disconnect();

  wifiManager.resetWiFiCredentials();
}

// ************************************************************
// Reset everything
// ************************************************************
void resetAll() {
  resetOptions();
  resetWiFi();
}

// ************************************************************
// Utilities
// ************************************************************
void getI2CScanHandler(AsyncWebServerRequest *request) {
  debugMsgUtl("Got I2C scan request");
  
  AsyncJsonResponse * response = new AsyncJsonResponse();
  response->addHeader("Server", "ESP Async Web Server");
  JsonObject& root = response->getRoot();

  byte error, address;
  int nDevices;
  nDevices = 0;
  for(address = 1; address < 127; address++ ) {
    Wire.beginTransmission(address);
    error = Wire.endTransmission();
    if (error == 0) {
      debugMsgUtl("I2C device found at address 0x" + String(address, HEX));
      root["I2C"+String(address)] = "found";
      nDevices++;
    }
    else if (error==4) {
      debugMsgUtl("Unknown error at address 0x" + String(address, HEX));
    }    
  }
  if (nDevices == 0) {
    debugMsgUtl("No I2C devices found");
  }
  else {
    debugMsgUtl("done");
  }

  response->setLength();
  request->send(response);
}

// ************************************************************
// Utilities
// ************************************************************
void getSPIFFSScanHandler(AsyncWebServerRequest *request) {
  debugMsgUtl("Got SPIFFS scan request");
  
  AsyncJsonResponse * response = new AsyncJsonResponse();
  response->addHeader("Server", "ESP Async Web Server");
  JsonObject& responseRoot = response->getRoot();

  responseRoot["FILE Listing"] = "";
  File root = SPIFFS.open("/");
  File file = root.openNextFile();
 
  int i = 1;
  while(file){ 
      responseRoot["FILE " + String(i) + ": "] = String(file.name());
      file = root.openNextFile();
      i++;
  }

  debugMsgUtl("done");

  response->setLength();
  request->send(response);
}

// ************************************************************
// Subscribe the calling task to the watchdog. The TWDT itself is already
// running (started by the IDF), so this just sets our timeout and panic
// behaviour and adds this task to the watched list.
// ************************************************************
void enableWatchdog() {
  esp_task_wdt_init(WDT_TIMEOUT, true);
  esp_task_wdt_add(NULL);
}

// ************************************************************
// Unsubscribe the calling task from the watchdog. Used around operations that
// legitimately block for longer than WDT_TIMEOUT, such as an OTA upload.
// ************************************************************
void disableWatchdog() {
  esp_task_wdt_delete(NULL);
}

// ************************************************************
// Reset the Watchdog timeout
// ************************************************************
void feedWatchdog() {
  esp_task_wdt_reset();
}

//**********************************************************************************
//**********************************************************************************
//*                          Radio Web Interface                                   *
//**********************************************************************************
//**********************************************************************************


// ************************************************************
// Serve a page from SPIFFS
//
// request->send(SPIFFS, ...) answers a missing file with 501 "Handler did not
// handle the request", because beginResponse() returns NULL and the request
// then ends with no response at all. That reads like a routing fault rather
// than what it is - a file that was never uploaded - so check first and say so.
// ************************************************************
void sendSpiffsPage(AsyncWebServerRequest *request, const char *path, const char *contentType) {
  if (!SPIFFS.exists(path)) {
    debugMsgUtl(String("Not in SPIFFS: ") + path);
    request->send(404, "text/plain",
                  String(path) + " is not on the filesystem.\n"
                  "Upload the filesystem image as well as the firmware.");
    return;
  }
  request->send(SPIFFS, path, contentType);
}

// ************************************************************
// Serve the radio web page
// ************************************************************
void radioPageHandler(AsyncWebServerRequest *request) {
  sendSpiffsPage(request, "/web/radio.html", "text/html");
}

// ************************************************************
// GET /api/stations - return station list as JSON array
// ************************************************************
void getStationsHandler(AsyncWebServerRequest *request) {
  if (!SPIFFS.exists("/config/stations.json")) {
    request->send(200, "application/json", "[]");
    return;
  }
  request->send(SPIFFS, "/config/stations.json", "application/json");
}

// ************************************************************
// POST /api/stations - add a station
// ************************************************************
void postStationHandler(AsyncWebServerRequest *request) {
  String name = request->hasArg("name") ? request->arg("name") : "";
  String url = request->hasArg("url") ? request->arg("url") : "";

  if (name.length() == 0 || url.length() == 0) {
    request->send(200, "application/json", "{\"status\":\"Name and URL required\"}");
    return;
  }

  if (spiffsStorage.appendStation(name, url)) {
    request->send(200, "application/json", "{\"status\":\"Station added\"}");
  } else {
    request->send(200, "application/json", "{\"status\":\"Failed to save\"}");
  }
}

// ************************************************************
// POST /api/stations/delete - delete a station by index
// ************************************************************
void deleteStationHandler(AsyncWebServerRequest *request) {
  if (!request->hasArg("index")) {
    request->send(200, "application/json", "{\"status\":\"Index required\"}");
    return;
  }

  int idx = request->arg("index").toInt();
  if (spiffsStorage.deleteStation(idx)) {
    request->send(200, "application/json", "{\"status\":\"Station deleted\"}");
  } else {
    request->send(200, "application/json", "{\"status\":\"Invalid index\"}");
  }
}

// ************************************************************
// GET /api/status - return current playback status
// ************************************************************
void getStatusHandler(AsyncWebServerRequest *request) {
  AsyncResponseStream *response = request->beginResponseStream("application/json");
  DynamicJsonBuffer jsonBuffer;
  JsonObject &root = jsonBuffer.createObject();

  root["playing"] = radioOutputManager.isPlaying();
  root["volume"] = volume;

  root["station"] = radioOutputManager.getStationName();
  root["url"] = radioOutputManager.getUrl();

  root.printTo(*response);
  request->send(response);
}

// ************************************************************
// POST /api/play - play a station by index
// ************************************************************
void postPlayHandler(AsyncWebServerRequest *request) {
  int idx = request->hasArg("index") ? request->arg("index").toInt() : 0;
  String name, url;
  if (!spiffsStorage.getStation(idx, name, url) && idx != 0) {
    idx = 0;
    spiffsStorage.getStation(idx, name, url);
  }
  if (name.length() > 0) {
    float gain = (volume / 100.0f) * MAX_GAIN;
    radioOutputManager.startRadioStream(url, name, gain, idx);
    request->send(200, "application/json", "{\"status\":\"Playing\"}");
  } else {
    request->send(200, "application/json", "{\"status\":\"No stations\"}");
  }
}

// ************************************************************
// POST /api/stop - stop playback
// ************************************************************
void postStopHandler(AsyncWebServerRequest *request) {
  radioOutputManager.StopPlaying();
  request->send(200, "application/json", "{\"status\":\"Stopped\"}");
}

// ************************************************************
// POST /api/volume - set volume 0-100
// ************************************************************
void postVolumeHandler(AsyncWebServerRequest *request) {
  if (request->hasArg("volume")) {
    int vol = request->arg("volume").toInt();
    if (vol < 0) vol = 0;
    if (vol > 100) vol = 100;
    volume = vol;
    radioOutputManager.setVolume(volume);
    request->send(200, "application/json", "{\"status\":\"OK\"}");
  } else {
    request->send(200, "application/json", "{\"status\":\"Volume required\"}");
  }
}
