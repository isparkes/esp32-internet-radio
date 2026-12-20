# ESP32 Internet Radio

A self-contained internet radio built around an ESP32-WROOM-32 and a PCM5102A
I2S DAC. It streams MP3 radio stations over WiFi, is driven locally by a 128x64
OLED display with a rotary encoder and two buttons, and serves its own web
interface for station management and diagnostics.

This repository holds the whole project: the KiCad hardware design for a
dedicated board, and the PlatformIO firmware that runs on it.

```
InternetRadio/
├── Hardware/          KiCad 10 schematic and PCB for the dedicated board
├── Software/          PlatformIO firmware, web assets and default data
├── USER_MANUAL.md     Building, connecting and operating the radio
├── LICENSE            Attribution-NonCommercial, covers hardware and firmware
└── README.md          This file
```

---

## Documentation

| Document | Covers |
|----------|--------|
| [USER_MANUAL.md](USER_MANUAL.md) | The whole product: what you need, how to wire it up, first power-on, controls, menu, web interface, troubleshooting |
| [Hardware/README.md](Hardware/README.md) | Hardware reference: power tree, circuit description, bill of materials, connector pinouts, board data, assembly and bring-up |
| [Software/README.md](Software/README.md) | Firmware overview, build commands, feature list, compile-time options |
| [Software/SPECIFICATION.md](Software/SPECIFICATION.md) | Firmware internals: architecture, tasks, storage layout, REST API, state machines |

Start with the [user manual](USER_MANUAL.md) if you want to build or use a
radio. Start with [Hardware/README.md](Hardware/README.md) if you want to
understand or modify the board, and
[Software/SPECIFICATION.md](Software/SPECIFICATION.md) if you want to
understand or modify the firmware.

---

## What it does

- **Streams MP3 internet radio** with ICY metadata, so the station's current
  track scrolls across the display
- **Keeps its station list on the device** — no account, app or cloud service
  is involved anywhere in the design
- **Finds a network on its own.** With no stored credentials it alternates
  between WPS and a captive portal, counting down on the display, until it gets
  online
- **Is controlled locally or remotely** — rotary encoder and OLED menu on the
  bench, web interface from a phone
- **Updates over the air.** Two app partitions, so a failed upload leaves the
  working firmware in place
- **Survives a dropped stream** by resyncing on its own, and reports what it is
  doing through a flashing status LED and an RGB indicator

2.4 GHz WiFi only — that is a limitation of the ESP32's radio, not of the design.

---

## The hardware in one page

A single 70.5 × 56 mm two-layer board carrying everything but the display,
encoder and buttons, which live on a loom so they can be mounted in an
enclosure front panel.

```
  12 V in ──▶ D1 ──▶ MC34063A buck ──▶ 5 V ──┬──▶ AMS1117-3.3  ──▶ 3V3ESP ──▶ ESP32-WROOM-32
  (J3 pin 2)   reverse-     + L1 100uH       │                                      │
               polarity                      ├──▶ ME6211C33 LDO ──▶ 3V3D   ──▶ PCM5102A  I2S
  5 V in ─────────────────────────────────▶  │                                digital   ◀──┘
  (J3 pin 1, bypasses the buck)              ├──▶ ME6211C33 LDO ──▶ 3V3A   ──▶ PCM5102A
                                             │                                analog + charge pump
                                             └──▶ WS2812B RGB indicator             │
                                                                                    ▼
  SV1 ──▶ OLED (I2C) + rotary encoder + 2 buttons            RC filter + attenuator ──▶ J2 line out
  SV2 ──▶ 3.3 V USB-serial, for the first flash only
```

Three separate 3.3 V rails — one for the ESP32, one for the DAC's digital side
and one for its analog side and charge pump — keep the radio's switching noise
out of the audio. The output of the DAC passes through a 470 Ω / 2.2 nF
reconstruction filter and a resistive attenuator, and leaves on a 3-pin header
at roughly 0.5 Vrms: a **line-level output for an amplifier or active speakers**,
not a headphone drive.

Full detail, including the bill of materials, is in
[Hardware/README.md](Hardware/README.md).

### Pin assignment

| Function | ESP32 GPIO | Net | Goes to |
|----------|-----------|-----|---------|
| I2S bit clock | 4 | `BCK` | PCM5102A pin 13 |
| I2S word clock | 19 | `LRCK` | PCM5102A pin 15 |
| I2S data | 18 | `DIN` | PCM5102A pin 14 |
| DAC soft mute | 32 | `XSMT` | PCM5102A pin 17, 10k pull-down |
| I2C data | 14 | `SDA` | SV1 pin 2 — OLED |
| I2C clock | 27 | `SCL` | SV1 pin 3 — OLED |
| Encoder A | 25 | `ENC_A` | SV1 pin 5 |
| Encoder B | 33 | `ENC_B` | SV1 pin 6 |
| Encoder button | 26 | `ENC_BTN` | SV1 pin 4 |
| Confirm button | 13 | `BTN_CONF` | SV1 pin 1 |
| Back button | 35 | `BTN_BACK` | SV1 pin 7, 10k pull-up (input-only pin) |
| Status LED | 2 | `BUILTIN_LED` | D5 on the board |
| RGB LED data | 21 | `LED_DATA` | WS2812B D4 on the board |
| Serial RX / TX | 3 / 1 | `RXD` / `TXD` | SV2 pins 3 and 4 |

---

## The software in one page

PlatformIO, Arduino framework on ESP-IDF 4.4, built for a 4 MB ESP32 with a
custom partition table that gives two 1536 KB app slots and 896 KB of SPIFFS.

MP3 decoding runs in its own FreeRTOS task at priority 3 so that display
redraws, WiFi work and the web server cannot interrupt the audio. A ring
buffer in front of the decoder absorbs network jitter — 256 KB from PSRAM where
the module has it, otherwise up to 32 KB from SRAM. Stereo balance is applied
to the decoded samples by a subclass of the ESP8266Audio I2S output.

Stations, configuration and lifetime statistics are JSON files in SPIFFS; the
web pages are served from there too.

```bash
cd Software
pio run                      # build firmware
pio run --target upload      # flash firmware over serial
pio run --target uploadfs    # flash the SPIFFS image (web pages, defaults)
pio device monitor           # 115200 baud
```

After the first serial flash, both images can be replaced over WiFi from
`/update` and `/updatefs`.

---

## Getting from here to a working radio

1. **Have the board made and populate it** — see
   [Hardware/README.md](Hardware/README.md) for the bill of materials and
   assembly notes.
2. **Wire up the display loom and the audio and power connectors** — see
   [USER_MANUAL.md §2](USER_MANUAL.md#2-what-you-need).
3. **Bring the board up and flash it** — power rails first, then the firmware
   and the filesystem image over a USB-serial adapter on SV2. The board has no
   USB interface and no auto-reset circuit, so the first flash needs the BOOT
   and EN test pads; [Hardware/README.md §8](Hardware/README.md#8-bring-up-and-first-flash)
   gives the sequence.
4. **Put it on your WiFi** — it will go looking for a network by itself; press
   the WPS button on your router, or join the `ESP32-xxxxxx` network it offers
   and fill in the setup page. [USER_MANUAL.md §5](USER_MANUAL.md#5-connecting-to-wifi).
5. **Add your stations** from the `/radio` web page and save your preferred
   volume and station with **System → Save Config**.

---

## Status

The board design in `Hardware/` is a working revision of the dedicated PCB; the
firmware reports itself as `INR-ESP32 1.0.1.0`. The design has not been tested
against any safety, EMC or radio standard and carries no warranty — see the
license.

---

## License

The firmware and the hardware design are both covered by a single strict
Attribution-NonCommercial license — see [`LICENSE`](LICENSE) for the full text.

In short: attribution to Ian Sparkes is required, and commercial use is not
permitted without a separate written license. That applies as much to selling
boards built from the design in [`Hardware/`](Hardware) as to selling the
firmware.

Third-party libraries keep their own licenses. Note in particular that
ESP8266Audio is GPL-3.0, as is `Software/lib/AudioFileSourceICYStreamSecure/`,
which is derived from it, and that ESPAsyncWebServer, AsyncTCP and Time are
LGPL. The non-commercial restriction does not apply to those components, and
anyone distributing a compiled firmware image has to satisfy the GPL and the
LGPL as well. See clause 6 of the license.

Copyright (c) 2025-2026 Ian Sparkes. All rights reserved.
