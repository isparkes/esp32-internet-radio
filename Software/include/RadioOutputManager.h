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

#include <AudioFileSource.h>
#include <AudioFileSourceBuffer.h>
#include <AudioFileSourceICYStream.h>
#include "AudioFileSourceICYStreamSecure.h"
#include <AudioGeneratorTalkie.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>
#include "AudioOutputI2SBalance.h"

#include "Defs.h"
#include "DebugManager.h"

static const size_t PSRAM_BUFFER_SIZE = 256 * 1024;
static const size_t SRAM_BUFFER_MAX  =  32 * 1024;

static void StatusCallback(void *cbData, int code, const char *string);
static void MDCallback(void *cbData, const char *type, bool isUnicode, const char *string);

class RadioOutputManager_ {
    private:
      RadioOutputManager_() = default; // Make constructor private
  
    public:
      static RadioOutputManager_ &getInstance(); // Accessor for singleton instance
  
      RadioOutputManager_(const RadioOutputManager_ &) = delete; // no copying
      RadioOutputManager_ &operator=(const RadioOutputManager_ &) = delete;

    public:
      void initializeAudioOutput();
      void playStartupJingle();
      void startRadioStream(String url, String stationName, float gain, int stationIdx);
      void stopRadioStream();
      void StartPlaying();
      void requestAutoPlay();   // Start playing as soon as WiFi is available
      void StopPlaying();
      void audioOncePerSecond();
      void audioOncePerHour();
      void audioOncePerLoop();
      bool isPlaying() { return playing; }
      bool isReconnecting() { return reconnecting; }

      // Whether the stream now open is a TLS one. Latched when the source is
      // created rather than derived from the URL on demand, so callers in the
      // main loop don't pay for a String compare on every pass.
      bool isSecureStream() const { return _secure; }
      bool isMuted() { return (_fgain == 0.0f); }
      bool togglePlay() {
        if (playing) {
          StopPlaying();
          return false;
        } else {
          StartPlaying();
          return true;
        }
      }

      // Volume control (0-100)
      void setVolume(int vol);

      // Stereo balance (-100 = full left, 0 = centre, +100 = full right)
      void setBalance(int balance);
      int getBalance() const { return _balance; }

      String getStationName() { return _stationName; }
      int getStationIndex() const { return _stationIdx; }
      String getUrl() { return _url; }
      const char* getSongTitle() { return _songTitle; }
      int getBufferFillPercent() const {
        if (!buff || audioBufferSize == 0) return 0;
        return (int)((uint32_t)buff->getFillLevel() * 100UL / audioBufferSize);
      }
      void setSongTitle(const char* title) {
        strncpy(_songTitle, title, sizeof(_songTitle) - 1);
        _songTitle[sizeof(_songTitle) - 1] = '\0';
      }
      uint32_t getStreamsPlayed() const { return _streamsPlayed; }
      uint32_t getFramesDecoded() const { return _framesDecoded; }

    private:
      AudioFileSource *file = nullptr;
      AudioFileSourceBuffer *buff = nullptr;
      AudioGeneratorMP3 *mp3 = nullptr;
      AudioOutput *out = nullptr;
      uint8_t *audioBuffer = nullptr;
      size_t audioBufferSize = 0;

      float _fgain = DEFAULT_GAIN;
      int _balance = DEFAULT_AUDIO_BALANCE;
      String _url = "";
      bool _secure = false;
      String _stationName = "";
      int _stationIdx = DEFAULT_STATION;
      char _songTitle[64] = "";
      volatile bool playing = false;
      volatile bool audioTaskRunning = false;
      TaskHandle_t audioTaskHandle = nullptr;
      StackType_t* audioTaskStack = nullptr;    // PSRAM-allocated task stack
      StaticTask_t* audioTaskTCB = nullptr;     // Task control block (DRAM)
      bool audioInlineMode = false;             // true when running decoder in main loop (no task)
      uint32_t _streamsPlayed = 0;
      volatile uint32_t _framesDecoded = 0;
      volatile bool streamFailed = false;  // set by audio task when mp3->loop() returns false unexpectedly
      bool reconnecting = false;           // true while waiting to retry after a stream failure
      unsigned long reconnectAt = 0;       // millis() timestamp to attempt reconnect
      static const unsigned long RECONNECT_DELAY_MS = 5000;
      static const unsigned long RECONNECT_WIFI_WAIT_MS = 15000;
      bool autoPlayPending = false;        // waiting for WiFi to start playing at boot
      unsigned long autoPlayGiveUpAt = 0;  // millis() timestamp to stop waiting
      static const unsigned long AUTOPLAY_WIFI_WAIT_MS = 60000;

      static void audioTask(void *param);
  };
  
  // free function link to the class function
  extern void debugManagerLink(String message);
  
  extern RadioOutputManager_ &radioOutputManager;