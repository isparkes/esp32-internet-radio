/*
    AudioFileSourceICYStreamSecure
    Drop-in replacement for AudioFileSourceICYStream with https:// support.
    Uses WiFiClientSecure with setInsecure() - no CA certificate required.
    Works identically for http:// streams.

    Derived from AudioFileSourceICYStream and AudioFileSourceHTTPStream in the
    ESP8266Audio library.

    Copyright (C) 2017  Earle F. Philhower, III
    Copyright (C) 2025-2026  Ian Sparkes  (https support, modifications)

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.

    NOTE: this file is GPL-3.0 and is NOT covered by the non-commercial terms
    in the LICENSE file at the root of this repository. See clause 6 there.
*/

#pragma once

#if defined(ESP32)

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <AudioFileSource.h>

class AudioFileSourceHTTPStreamSecure : public AudioFileSource {
  friend class AudioFileSourceICYStreamSecure;
public:
  AudioFileSourceHTTPStreamSecure();
  AudioFileSourceHTTPStreamSecure(const char *url);
  virtual ~AudioFileSourceHTTPStreamSecure() override;

  virtual bool open(const char *url) override;
  virtual uint32_t read(void *data, uint32_t len) override;
  virtual uint32_t readNonBlock(void *data, uint32_t len) override;
  virtual bool seek(int32_t pos, int dir) override;
  virtual bool close() override;
  virtual bool isOpen() override;
  virtual uint32_t getSize() override;
  virtual uint32_t getPos() override;

  bool SetReconnect(int tries, int delayms) { reconnectTries = tries; reconnectDelayMs = delayms; return true; }
  void useHTTP10() { http.useHTTP10(true); }

  enum { STATUS_HTTPFAIL=2, STATUS_DISCONNECTED, STATUS_RECONNECTING, STATUS_RECONNECTED, STATUS_NODATA };

private:
  virtual uint32_t readInternal(void *data, uint32_t len, bool nonBlock);
  WiFiClientSecure client;  // handles both http and https; setInsecure() called in open()
  HTTPClient http;
  int pos;
  int size;
  int reconnectTries;
  int reconnectDelayMs;
  char saveURL[128];
};

class AudioFileSourceICYStreamSecure : public AudioFileSourceHTTPStreamSecure {
public:
  AudioFileSourceICYStreamSecure();
  AudioFileSourceICYStreamSecure(const char *url);
  virtual ~AudioFileSourceICYStreamSecure() override;

  virtual bool open(const char *url) override;

private:
  virtual uint32_t readInternal(void *data, uint32_t len, bool nonBlock) override;
  int icyMetaInt;
  int icyByteCount;
};

#endif // ESP32
