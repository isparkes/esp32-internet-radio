# Internet Radio — Technical Specification

## Overview

ESP32-based internet radio that streams MP3 audio over WiFi to an I2S DAC. User interaction via a 128x64 OLED display with rotary encoder and buttons. Remote control via a web interface.

Software version: `INR-ESP32 1.0.1.0`

## System Architecture

### Processor and Memory

- **MCU**: ESP32 (dual-core Xtensa LX6, 240 MHz)
- **Flash**: 4MB QSPI
- **RAM**: 520KB SRAM
- **Framework**: Arduino (ESP-IDF 4.4.x underlying)
- **Build system**: PlatformIO (espressif32 platform)

### Flash Partition Layout

| Partition | Type | Offset | Size |
|-----------|------|--------|------|
| nvs | data | 0x9000 | 20 KB |
| otadata | data | 0xE000 | 8 KB |
| app0 | app (ota_0) | 0x10000 | 1536 KB |
| app1 | app (ota_1) | 0x190000 | 1536 KB |
| spiffs | data | 0x310000 | 896 KB |
| coredump | data | 0x3F0000 | 64 KB |

Two app partitions so firmware can be updated over the air; the running image is
limited to 1536 KB as a result.

### Memory Budget (typical)

- RAM usage: ~16.5% of 320 KB
- Flash usage: ~83% of 1.5 MB app partition

## Audio Subsystem

### Radio Mode

1. `AudioFileSourceICYStream` opens an HTTP stream URL with ICY metadata support
2. `AudioFileSourceBuffer` provides a ring buffer to absorb network jitter — 256 KB from PSRAM where present, otherwise up to 32 KB from SRAM (`PSRAM_BUFFER_SIZE` / `SRAM_BUFFER_MAX`)
3. `AudioGeneratorMP3` decodes the MP3 stream
4. `AudioOutputI2SBalance` (an `AudioOutputI2S` subclass) applies the stereo balance and sends PCM samples to the I2S peripheral

The MP3 decode loop runs on a dedicated FreeRTOS task pinned to **core 1** at priority 3 with a 4096-byte stack. It outranks the main loop, so display, WiFi and web-server work cannot interrupt the decoder.

### Volume Control

- Integer range: 0–100 (stored in global `volume`)
- Mapped to float gain 0.0–1.2 (`MAX_GAIN`) via `AudioOutputI2S::SetGain()`
- Adjustable via rotary encoder on status screen or web interface
- Not saved as it changes; System → Save Config snapshots it to `config.json`, and it is restored on the next boot

### Balance Control

- Integer range: -100 (full left) to +100 (full right), 0 = centre, stored as `AudioBalance`
- Applied in `AudioOutputI2SBalance::ConsumeSample()` (`include/AudioOutputI2SBalance.h`) as a Q8 fixed-point scale per channel — two multiplies and two shifts per frame
- Attenuates the opposite channel only; it never boosts, so it cannot add clipping on top of the gain stage
- Mono streams are duplicated to stereo in the subclass, which reports stereo to the base class so that `MakeSampleStereo16()` cannot overwrite the balanced right channel
- A new output object is created per stream, so the balance is re-applied in `StartPlaying()` alongside the gain
- Adjustable via the Audio menu; persisted in `config.json`

### Play at Start

With `PlayOnStart` set, the saved station starts playing by itself after a boot.
WiFi association takes a few seconds, so `setup()` only registers the request
(`requestAutoPlay()`) and `audioOncePerLoop()` starts playback once WiFi is up,
giving up after 60 seconds. Any stop — menu, web or status screen — cancels a
request that has not fired yet.

### I2S Configuration

| Signal | GPIO |
|--------|------|
| BCLK | 4 |
| LRC (WSEL) | 19 |
| DOUT | 18 |
| XSMT (soft mute) | 12 |

Connected to an on-board PCM5102A DAC. Its SCK pin is grounded, so the DAC
derives its clock internally and the ESP32 sends no master clock. XSMT is held
at ground by GPIO12's internal pull-down (there is no external resistor), so
the DAC comes up muted; `initializeAudioOutput()` drives GPIO 12 high to
release the mute before the startup jingle plays. GPIO12 is the flash-voltage
strapping pin and must never be pulled high at power-on.

## Display and Menu System

### Hardware

- SH1106 128x64 monochrome OLED, I2C (SDA=14, SCL=27 - not the ESP32 defaults,
  so `Wire.begin()` is always called with the pins)
- Adafruit SH110X + GFX libraries

### Input

| Control | GPIO | Function |
|---------|------|----------|
| Encoder CLK | 25 | Scroll/adjust values |
| Encoder DT | 33 | Direction sense |
| Encoder SW | 26 | Click to select |
| Confirm | 13 | Play/confirm action |
| Back | 32 | Navigate back |

The encoder, the buttons and the display's I2C bus all arrive on one connector
(SV1). Every button uses the ESP32's internal pull-up. `MenuSystem::begin()`
still checks for a pin number of 34 or above and configures such a pin as plain
`INPUT`, since GPIO 34-39 are input only with no pull-up; none of the current
assignments needs it.

### Menu Hierarchy

```
Status Screen (default)
  └─ [Encoder click] → Main Menu
      ├─ Stations
      │   └─ Station 1..N (play)
      ├─ Audio
      │   ├─ Play
      │   ├─ Stop
      │   ├─ Balance (0=mid) (stereo balance, -100..+100)
      │   └─ Play at Start (ON/OFF toggle)
      ├─ WiFi
      │   ├─ Disconnect WiFi (when connected)
      │   ├─ Reconnect Prev (when credentials stored)
      │   ├─ Connect WPS
      │   ├─ SmartConfig
      │   ├─ Access Point
      │   ├─ Scan WiFi
      │   ├─ Enter SSID (string editor)
      │   └─ Enter Password (string editor)
      └─ System
          ├─ Restart Device
          ├─ Save Config (also snapshots current volume and station)
          ├─ WiFi at Start (ON/OFF toggle)
          ├─ Blank (0=off) (OLED blanking timeout, minutes)
          ├─ Debug 10m (debug builds only)
          └─ Reset WiFi
              ├─ No - cancel
              └─ Yes - reset
```

The status screen shows: title bar, play/stop/resync icon, playback state, volume bar, buffer fill bar, and a scrolling song title. The encoder adjusts volume, confirm button toggles play/stop, encoder click enters the menu, back button shows a 3-second info overlay.

The back button cycles through four info pages, each shown for `GEEK_INFO_TIMEOUT_MS` (3 seconds) after the last press. Pressing back while a page is up moves to the next page; once the overlay has timed out, the next press starts again at System Info:

1. **System Info** - IP, free heap, streams played, frames decoded, total play time
2. **WiFi Info** - SSID, IP, gateway, signal strength (dBm and %), MAC address. When not connected: the configured SSID, whether credentials are saved, the WiFi-at-start setting and the MAC address
3. **Station Info** - station name, position in the station list, stream URL (over two lines), playback state and buffer fill
4. **Build Info** - firmware version, compile date and time, sketch size against the app partition, flash size and CPU clock, ESP-IDF version

Holding the back button down inhibits the timeout: while the pin reads low,
`renderRadioStatus()` keeps pushing `geekInfoUntil` out by the full timeout and
calls `resetActivity()`, so neither the overlay nor the screen saver can take the
page away. The countdown restarts from the release. The ISRs are edge-triggered
and report one event per press, so the held state is sampled from the pin by
`MenuSystem::isBackButtonHeld()`; the press that starts a hold still registers as
a click ~50 ms in, so a hold parks on the page after the one that was showing.

Menus are rebuilt dynamically when state changes (e.g., WiFi connects/disconnects).

### Display Blanking

The panel is blanked after `OledBlankMins` minutes without encoder or button
activity (0 disables blanking). While blanked nothing is rendered and no I2C
traffic is generated, so the display cannot couple interference into the audio.
Any encoder movement or button press wakes the panel; that first input is
swallowed so it only lights the screen rather than also acting on whatever was
under it. Audio playback is unaffected by blanking.

### Status LED

The onboard LED (GPIO 2) shows what the radio is doing:

| State | Pattern |
|-------|---------|
| Booting | Rapid flash, ~8/s — the first sign of life, started before anything else in `setup()` |
| Radio stopped | Dark |
| Radio playing | Slow flash, 100 ms every 2 s |
| Resyncing after a dropped stream | Medium flash, 2/s |

The pattern is produced by a low-priority FreeRTOS task (`TimerManager.cpp`) rather
than the main loop, because `setup()` blocks in several places — SPIFFS, WiFi and
the startup jingle — and the boot flash has to keep running through all of them.
The main loop sets the pattern from the playback state on every pass and also
services it, so the LED still works if the task could not be created.

`LED_ON_LEVEL` in `Defs.h` sets which logic level lights the LED; boards that wire
the LED between 3V3 and the pin need it set to `LOW`.

### RGB LED

A single WS2812B (D4, data on GPIO 21) shows the transport in use at a glance:

| State | Colour |
|-------|--------|
| Stopped | Red |
| Playing an http stream | Green |
| Playing an https stream | Blue |

Reconnecting after a dropped stream shows red: nothing is coming out of the
DAC, so it is not distinguished from stopped. The flashing status LED above is
what tells the two apart.

`RgbLedManager.cpp` drives it with the core's `neopixelWrite()`, which clocks
the 24 bits out over the RMT peripheral — no extra library. The call blocks for
roughly 30 us, so the LED is only written when the colour changes rather than
on every pass of the main loop. `RGB_LED_LEVEL` in `RgbLedManager.h` sets the
brightness of the lit channel; it is deliberately low, as a WS2812B at full
scale is far brighter than an indicator needs to be.

Which colour to show is decided from `isPlaying()` and `isSecureStream()`. The
latter is latched when the stream source is created rather than re-derived from
the URL, so the main loop does no string work on every pass.

## WiFi Management

### Connection Methods

1. **Auto-reconnect** — connects to last stored AP on boot (if `WifiOnAtStart` enabled)
2. **WPS** — push-button WPS pairing
3. **SmartConfig** — ESP-Touch from Espressif app
4. **Captive Portal** — opens AP mode with DNS spoofing, serves credential entry page
5. **Manual** — SSID/password entry via OLED menu string editor

`Reset WiFi` under System clears the stored credentials, but only after a
confirmation submenu (`No - cancel` / `Yes - reset`). That submenu is rebuilt by
both `buildSystemMenuDynamic()` and `buildRadioMenus()`, because
`clearMenuItems()` deletes a child menu along with its parent item.

### No-Network Acquisition Cycle

With no usable network the radio has nothing to do, so rather than sitting on a
dead status screen it goes looking for one. `WiFiManager_` runs a small state
machine (`WiFiAcqPhase`: `OFF`, `ARMED`, `WPS`, `PORTAL`) driven from
`updateAcquisition()`, called once per main loop pass by `wifiOncePerLoop()`.

`setup()` arms it when WiFi is wanted but not yet established:

| Condition at boot | Action |
|-------------------|--------|
| `WifiOnAtStart` off | nothing — WiFi is deliberately off |
| Credentials stored | `connectToLastAP()`, then `armAcquisition(WIFI_CONNECT_GRACE_SECS)` |
| No credentials | `armAcquisition(0)` — straight into the cycle |

The grace period (`ARMED`) gives the stored AP time to answer before the cycle
takes over. After that the phases alternate indefinitely: `WPS` for
`WIFI_WPS_PHASE_SECS`, then `PORTAL` for `WIFI_PORTAL_PHASE_SECS`, back to
`WPS`, and so on. Entering `PORTAL` opens the soft AP and the DNS responder;
leaving it calls `closeAccessPortal()`. The timings are indicative only — a
phase ends on whichever loop pass notices it has expired, and the comparison is
rollover-safe (`(long)(millis() - _acqPhaseEnd) >= 0`).

| Define (`Defs.h`) | Default | Meaning |
|-------------------|---------|---------|
| `WIFI_CONNECT_GRACE_SECS` | 20 | Wait for the stored AP before cycling |
| `WIFI_WPS_PHASE_SECS` | 60 | Length of the WPS phase |
| `WIFI_PORTAL_PHASE_SECS` | 120 | Length of the captive portal phase |

While acquiring, `renderRadioStatus()` hands over to `renderAcquisitionScreen()`,
which replaces the status screen with `--- No WiFi ---`, what the user is meant
to do about it (press the router's WPS button, or join the soft AP and browse to
its address) and a large countdown to the next phase change.

Two things stop the cycle:

- **Connecting.** `ARDUINO_EVENT_WIFI_STA_GOT_IP` calls `stopAcquisition()`, and
  so does any WiFi menu action that takes over manually. WPS FAILED/TIMEOUT
  events are swallowed while the portal phase is running, because the WPS
  attempt they refer to has already been abandoned.
- **Someone using the portal.** The captive portal handler calls
  `portalEngaged()` on every page hit. `updateAcquisition()` then returns early,
  so the portal stays open for as long as it takes to type a password in, and
  the display switches to *Portal in use / Enter WiFi details / on your device*
  with no countdown.

### mDNS

Device registers as `<hostname>.local` for local network discovery.

## Web Interface

### Pages

| URL | Source | Description |
|-----|--------|-------------|
| `/` | SPIFFS `/web/index.html` | Landing page with navigation |
| `/radio` | SPIFFS `/web/radio.html` | Radio control panel (station list, playback, volume) |
| `/web/diags.html` | SPIFFS | System diagnostics display |
| `/web/portal.html` | SPIFFS | Captive portal WiFi setup |

All pages use inline CSS/JS with no external dependencies. Dark theme, mobile-responsive, max-width 480px.

### REST API

#### System

| Endpoint | Method | Request | Response |
|----------|--------|---------|----------|
| `/api/getSummary` | GET | — | `{ ip, mac, ssid, clockurl, version }` |
| `/api/getDiags` | GET | — | `{ uptime, playtime, heap, minfreeheap, cpufreq, sdkversion, sketchsize, flashsize, compiledate, sketchmd5, resetreason, partitions, features, ... }` |
| `/api/getConfig` | GET | — | `{ WifiOnAtStart }` |
| `/api/postConfig` | POST | JSON config fields | — |
| `/utils/restart` | GET | — | Reboots device |

#### Radio

| Endpoint | Method | Request | Response |
|----------|--------|---------|----------|
| `/api/stations` | GET | — | `[ { name, url }, ... ]` |
| `/api/stations` | POST | `{ name, url }` | — (saves to SPIFFS) |
| `/api/stations/delete` | POST | `{ index }` | — (saves to SPIFFS) |
| `/api/status` | GET | — | `{ playing, station, url, volume }` |
| `/api/play` | POST | `{ index }` | — |
| `/api/stop` | POST | — | — |
| `/api/volume` | POST | `{ volume: 0-100 }` | — |

#### WiFi

| Endpoint | Method | Request | Response |
|----------|--------|---------|----------|
| `/api/postWiFiCredentials` | POST | `{ ssid, password }` | — |
| `/api/credentials` | GET | — | `{ ssid, password }` |
| `/api/getWiFiNetworks` | GET | — | Connected: `{ connected: "true", SSID }`. Otherwise `{ connected: "false", SSIDs: [ ... ] }` |

A GET on `/api/getWiFiNetworks` answers from `lastWiFiScan` — the result of the
previous scan — and *then* asks for a new one, so the portal page shows results
one refresh behind. Its **Rescan** button works around that by firing a request,
waiting, and re-reading. The request only raises a flag:
`requestScanWiFiNetworks()` runs on the web server task, while the scan itself
is started from the main loop, as are the collection of its results and the
acquisition state machine. `processScanResults()` builds `lastWiFiScan` as a
de-duplicated, escaped JSON array of at most `MAX_PORTAL_SSIDS` (20) entries.
The OLED *Scan WiFi* menu does not use `lastWiFiScan` at all — it reads
`WiFi.scanComplete()` / `WiFi.SSID(i)` directly as the menu is rebuilt.

#### Utilities

| Endpoint | Method | Description |
|----------|--------|-------------|
| `/utils/resetwifi` | GET | Clear stored WiFi credentials |
| `/utils/scanI2C` | GET | Scan I2C bus, return found addresses |
| `/utils/scanSPIFFS` | GET | List all files in SPIFFS |
| `/utils/saveStats` | GET | Persist statistics to SPIFFS |
| `/utils/resetoptions` | GET | Reset config to defaults |
| `/utils/resetall` | GET | Factory reset all data |

## Persistent Storage (SPIFFS)

### File Layout

```
/config/
  config.json      — WiFi credentials, WifiOnAtStart flag, OledBlankMins, AudioBalance,
                     Volume, SelectedStation, PlayOnStart
  stats.json       — Usage counters (uptimeMins, playtimeMins)
  stations.json    — Radio station list [{ name, url }, ...]
/web/
  index.html       — Landing page
  diags.html       — Diagnostics page
  portal.html      — Captive portal page
```

### Station Storage

- Stored as a JSON array in `/config/stations.json`; no fixed limit on count
- Read directly from SPIFFS on demand — no in-memory array; each call to `getStationCount()`, `getStation()`, `appendStation()`, or `deleteStation()` opens, operates on, and closes the file
- Default station seeded automatically on first access if the file is absent: "Radio FFH" (`http://mp3.ffh.de/radioffh/hqlivestream.mp3`)
- The OLED Stations menu shows up to 9 stations (one callback slot per entry); the JSON file may contain more
- Managed via web interface (`/radio` page)

### Configuration (`config.json`)

- `WiFiSSID` / `WiFiPassword` — stored WiFi credentials
- `WifiOnAtStart` — boolean, auto-connect on boot
- `OledBlankMins` — OLED blanking timeout in minutes (0 = never blank, max 60, default 0)
- `AudioBalance` — stereo balance, -100 (full left) to +100 (full right), default 0 (centre)
- `Volume` — playback volume 0-100 as of the last Save Config, restored at startup (default 10)
- `SelectedStation` — index into `stations.json` as of the last Save Config, restored at startup; falls back to the first station if that index no longer exists (default 0)
- `PlayOnStart` — boolean, start playing the saved station once WiFi connects after a boot (default false)

### Statistics (`stats.json`)

- `uptimeMins` — total lifetime uptime in minutes
- `playtimeMins` — total lifetime play time in minutes, accumulated a second at a time while the stream is playing
- Saved once an hour, at midnight, and on demand via `/utils/saveStats`

## FreeRTOS Task Layout

| Task | Core | Priority | Stack | Purpose |
|------|------|----------|-------|---------|
| Main loop | 1 | 1 | default | WiFi, web server, menu, display |
| Audio decode | 1 | 3 | 4096 | MP3 stream decoding |
| Status LED | any | 1 | 2048 | Flashing the onboard LED |

The audio task yields with `vTaskDelay(1)` each iteration so the lower-priority
main loop still runs on core 1. If its stack cannot be allocated the decoder
falls back to running inline from `audioOncePerLoop()`.

### Watchdog

- The IDF task watchdog is already running at boot (5 s, panic on timeout) with the core 0 idle task subscribed; core 1 idle is not subscribed in this build, so `disableCore1WDT()` in `setup()` is defensive only
- `enableWatchdog()` at the end of `setup()` widens the timeout to `WDT_TIMEOUT` (15 s) and subscribes the main loop task; `feedWatchdog()` resets it once per second
- 15 s is chosen to clear the longest blocking call made from the loop task — opening a stream sits in the HTTP connect for up to ~5 s, longer over https
- An OTA upload blocks inside `ArduinoOTA.handle()` for the whole transfer, so the OTA `onStart` callback unsubscribes the loop task and `onEnd` / `onError` resubscribe it

## Build Configuration

### Key Build Flags

- `-Os` — optimize for size
- `-DCORE_DEBUG_LEVEL=0` — disable ESP-IDF debug output

### Compile-Time Options (`Configuration.h`)

| Define | Values | Description |
|--------|--------|-------------|
| `MENU_DISPLAY_SH1106` | `MENU_DISPLAY_SH1106` / `MENU_DISPLAY_SSD1306` | OLED controller type — set in `platformio.ini`, not here |
| `DEBUG` | `DEBUG` / `DEBUG_OFF` | Enable serial debug logging (currently `DEBUG`; costs ~34 KB of flash) |
| `FEATURE_MENU` | defined or not | Enable OLED menu system |
| `MAX_GAIN` | float (default 1.2) | Audio gain ceiling |
| `DEFAULT_OLED_BLANK_MINS` | int (default 0) | Factory default OLED blanking timeout, 0 = never |
| `MAX_OLED_BLANK_MINS` | int (default 60) | Longest blanking timeout selectable in the menu |
| `LED_ON_LEVEL` | `HIGH` / `LOW` (`Defs.h`) | Logic level that lights the onboard LED |
| `DEFAULT_AUDIO_BALANCE` | int (default 0) | Factory default stereo balance, 0 = centre |
| `MAX_AUDIO_BALANCE` | int (default 100) | Balance range limit, applied either side of centre |
| `AUDIO_BALANCE_STEP` | int (default 5) | Balance adjustment step in the menu |
| `DEFAULT_VOLUME` | int (default 10) | Volume used before anything has been saved |
| `DEFAULT_STATION` | int (default 0) | Station index used before anything has been saved |
| `DEFAULT_PLAY_ON_START` | bool (default false) | Whether a fresh config starts playing at boot |

## Known Constraints

- Web page polling (auto-refresh) causes audio breakup due to WiFi bandwidth contention; web pages use one-time data fetch only
- The dual OTA partition layout caps the app image at 1536 KB, which is most of the reason flash sits around 85% full with `DEBUG` enabled
- ArduinoJson v5 (not v6/v7) due to existing codebase patterns

---

## License

Copyright (c) 2025-2026 Ian Sparkes. All rights reserved.

The firmware and the hardware design are covered by a single
Attribution-NonCommercial license — see [`LICENSE`](../LICENSE) at the repository root.
Third-party components keep their own licenses, some of them GPL-3.0 or LGPL; see
clause 6 there.
