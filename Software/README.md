# Internet Radio

An ESP32-based internet radio with an OLED menu system and web interface. The radio is limited to 2.4GHz WiFi, determined by the ability of the ESP32 WiFi subsystem. Later versions of the ESP32 might relax this restriction.

## Documentation

- [../README.md](../README.md) — the project as a whole: hardware and software together
- [../USER_MANUAL.md](../USER_MANUAL.md) — building, connecting and operating the radio
- [../Hardware/README.md](../Hardware/README.md) — the board: circuit, bill of materials, connectors, bring-up
- [SPECIFICATION.md](SPECIFICATION.md) — technical specification: architecture, pin assignment, API, storage layout

## Hardware

- **ESP32-WROVER** (4MB flash + 4MB PSRAM) — PSRAM used for the audio streaming buffer
- **ESP32-WROOM** (4MB flash) — works without PSRAM too
- **PCM5102 I2S DAC** — stereo audio output
- **SH1106 1.3" OLED** — 128x64 I2C display with integrated rotary encoder
- **WS2812B RGB LED** — red stopped, green playing http, blue playing https
- **Rotary encoder** — volume control and menu navigation
- **Confirm/Back buttons** — menu interaction

### Pin Assignment

As wired on the board in [../Hardware](../Hardware).

| Function | GPIO | Net |
|----------|------|-----|
| I2S BCLK/BCK | 4 | BCK |
| I2S LRC/LCK | 19 | LRCK |
| I2S DOUT/DIN | 18 | DIN |
| DAC soft mute (XSMT) | 12 | XSMT |
| I2C SDA | 14 | SDA |
| I2C SCL | 27 | SCL |
| Encoder CLK | 25 | ENC_A |
| Encoder DT | 33 | ENC_B |
| Encoder SW | 26 | ENC_BTN |
| Confirm Button | 13 | BTN_CONF |
| Back Button | 32 | BTN_BACK |
| Status LED | 2 | BUILTIN_LED |
| RGB LED data | 21 | LED_DATA |

## Features

- **Internet Radio** — MP3 stream decoding with ICY metadata support, up to 9 configurable stations
- **Stereo Balance** — software L/R balance applied to the decoded samples, set from the Audio menu
- **OLED Menu System** — hierarchical menu with rotary encoder navigation
- **Info Pages** — back button cycles system, WiFi, station and build info over the status screen; hold it to keep a page up
- **Display Blanking** — optional idle timeout that blanks the OLED; any encoder or button input wakes it
- **Status LED** — rapid flash while booting, dark when stopped, slow flash while playing, medium flash while resyncing
- **Play at Start** — optionally resume the saved station by itself once WiFi connects after a boot
- **Web Interface** — station management, playback control, volume, and diagnostics
- **WiFi Management** — WPS, SmartConfig, captive portal, and manual credential entry
- **WiFi Acquisition** — with no network to join, the radio alternates WPS and the captive portal by itself, counting down on the display, until it gets online
- **Persistent Storage** — stations, configuration, and statistics saved to SPIFFS; System → Save Config also stores the current volume and station for the next boot
- **OTA Updates** — firmware and SPIFFS images uploadable over WiFi, plus ArduinoOTA

## Building

Requires [PlatformIO](https://platformio.org/).

```bash
# Build firmware
pio run

# Upload firmware
pio run --target upload

# Upload SPIFFS filesystem (web pages, default config)
pio run --target uploadfs

# Serial monitor
pio device monitor
```

## Web Interface

Once connected to WiFi, access the device at `http://<device-ip>/` or `http://<hostname>.local/`.

- **Home** (`/`) — landing page with links to controls, diagnostics, and restart
- **Radio Control** (`/radio`) — play/stop stations, manage station list, volume slider
- **Diagnostics** (`/web/diags.html`) — system info, uptime and total play time, memory, firmware, partition table
- **Firmware Update** (`/update`) — upload a new firmware image; `/updatefs` does the same for the SPIFFS image
- **WiFi Setup** (`/web/portal.html`) — served to any address while the captive portal is open: network list, Rescan button, credential entry

### REST API

| Endpoint | Method | Description |
|----------|--------|-------------|
| `/api/getSummary` | GET | IP, SSID, version |
| `/api/getDiags` | GET | System diagnostics |
| `/api/stations` | GET | List stations |
| `/api/stations` | POST | Add station |
| `/api/stations/delete` | POST | Delete station |
| `/api/status` | GET | Playback status |
| `/api/play` | POST | Play station by index |
| `/api/stop` | POST | Stop playback |
| `/api/volume` | POST | Set volume (0-100) |
| `/api/getWiFiNetworks` | GET | Last scan result, and starts a fresh scan |
| `/api/postWiFiCredentials` | POST | Store SSID/password from the portal |

## Configuration

The OLED controller is selected in `platformio.ini`, because it decides which
driver class the menu system is compiled against:

- `-DMENU_DISPLAY_SH1106` — 1.3" panels (the default)
- `-DMENU_DISPLAY_SSD1306` — 0.96" and 2.42" panels

Edit `include/Configuration.h` to change:

- `MAX_GAIN` — maximum audio gain (default 1.2)
- `DEFAULT_OLED_BLANK_MINS` — factory default display blanking timeout in minutes (default 0 = never blank)
- `MAX_OLED_BLANK_MINS` — longest blanking timeout selectable in the menu (default 60)
- `LED_ON_LEVEL` (in `Defs.h`) — logic level that lights the onboard LED; set to `LOW` if the LED is inverted
- `DEFAULT_AUDIO_BALANCE` — factory default stereo balance (default 0 = centre)
- `MAX_AUDIO_BALANCE` / `AUDIO_BALANCE_STEP` — balance range either side of centre and menu step size
- `DEBUG` — enable serial debug output (`DEBUG` or `DEBUG_OFF`; currently `DEBUG`)

Runtime settings — display blanking timeout and stereo balance — are changed from the
OLED menu and persisted to `/config/config.json`; the defines above only supply the
values used on a factory reset or for a config file written before the setting existed.

## Dependencies

- [ESP8266Audio](https://github.com/earlephilhower/ESP8266Audio) — MP3 decoding
- [ESPAsyncWebServer](https://github.com/esp32async/ESPAsyncWebServer) — async HTTP server
- [ArduinoJson 5](https://github.com/bblanchon/ArduinoJson) — JSON serialization
- [Adafruit SH110X](https://github.com/adafruit/Adafruit_SH110X) — OLED driver
- [Adafruit GFX](https://github.com/adafruit/Adafruit-GFX-Library) — graphics primitives

## License

The firmware and the hardware design are both covered by a single strict
Attribution-NonCommercial license — see [`LICENSE`](../LICENSE) at the repository root for the
full text. In short: attribution to Ian Sparkes is required, commercial use is not permitted
without a separate written license, and that applies as much to selling boards built from the
design in [`../Hardware`](../Hardware) as to selling the firmware. The hardware carries no
warranty and has not been tested against any safety, EMC or radio standard.

The third-party libraries listed above remain under their own licenses. Note in particular
that ESP8266Audio is GPL-3.0, as is `lib/AudioFileSourceICYStreamSecure/`, which is derived
from it, and that ESPAsyncWebServer, AsyncTCP and Time are LGPL. The non-commercial
restriction does not apply to those components, and anyone distributing a compiled firmware
image has to satisfy the GPL and the LGPL as well. See clause 6 of the license.
