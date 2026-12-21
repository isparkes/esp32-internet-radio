# ESP32 Internet Radio

A self-contained internet radio built around an ESP32-WROOM-32 and a PCM5102A
I2S DAC. It streams MP3 radio stations over WiFi, is driven locally by a 128x64
OLED display with a rotary encoder and two buttons, and serves its own web
interface for station management and diagnostics.

This repository holds the whole project: the KiCad hardware design for a
dedicated board, and the PlatformIO firmware that runs on it. **It can also be
built entirely from off-the-shelf modules, with no custom PCB and a handful of
resistors** — see [Two ways to build it](#two-ways-to-build-it).

```
InternetRadio/
├── Hardware/          KiCad 10 schematic and PCB for the dedicated board
├── Software/          PlatformIO firmware, web assets and default data
├── images/            Module photos, a render of the PCB and the module wiring diagram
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

## Two ways to build it

**You do not need the custom PCB.** The whole radio can be wired up from
off-the-shelf modules on a breadboard or a scrap of stripboard, and the
firmware is identical either way — the same binary runs on both, because the
board was designed around these modules rather than the other way round.

| | Modules | Dedicated PCB |
|---|---|---|
| Parts | 3 modules, 4 resistors, and 5 solder jumpers on the DAC | 70 placements, 0.65 mm pitch TSSOP |
| Audio quality | Good; the DAC module regulates its own 3.3 V from 5 V | Better; separate analog, digital and controller rails |
| Flashing | USB-C, plug in and go | 3.3 V USB-serial adapter, manual BOOT/EN for the first flash |
| Best for | Trying it out, or a one-off | A tidy build in a case |

The module route is the recommended place to start. The sections below
document each module and how it is wired.

### The modules

<table>
<tr>
<td width="33%"><img src="images/ESP32DevkitV1.png" width="100%"></td>
<td width="33%"><img src="images/PCM5102A.png" width="100%"></td>
<td width="33%"><img src="images/OLEDEncoder.png" width="100%"></td>
</tr>
<tr>
<td><b>ESP32 DevKit V1</b><br>38-pin, USB-C</td>
<td><b>GY-PCM5102A</b><br>I2S DAC breakout</td>
<td><b>OLED + encoder panel</b><br>9-pin combined module</td>
</tr>
</table>

**ESP32 DevKit V1 (38-pin).** Any ESP32 development board with the pins listed
in [Pin assignment](#pin-assignment) broken out will do; the 38-pin DevKit V1
in the photo is the usual one. It carries the USB-serial bridge, the auto-reset
circuit and EN and BOOT buttons, so flashing is just a USB cable — none of the
test-pad procedure the dedicated board needs. Its onboard LED is on GPIO2,
which is exactly where the firmware expects the status LED, so that works with
no wiring at all. A WROVER-based board with PSRAM gives the firmware a 256 KB
stream buffer instead of 32 KB.

**GY-PCM5102A DAC breakout** (the purple one). Carries the PCM5102A, its
decoupling and charge-pump capacitors, two 3.3 V regulators fed from `VIN` (one
for the analog side, one for the charge pump and logic), a 470 Ω resistor in
series with each output, a 3.5 mm line-out jack and `L`/`G`/`R` pads. Header
pins are `VIN`, `GND`, `LCK`, `DIN`, `BCK`, `SCK`, and the four holes numbered
1–4 below them are the FLT, DEMP, XSMT and FMT mode pins.

**This module will not work as it comes out of the bag.** It ships with every
jumper open, and five of them have to be set before it makes a sound — one on
the front, four on the back. This is the single most common reason a
module-built radio is silent.

#### Front: bridge the SCK jumper

Beside the `SCK` label, between it and the board edge, is a small two-pad
solder jumper. **Bridge it with a blob of solder.** That ties SCK to ground,
which tells the DAC to derive its own clock from BCK instead of waiting for a
master clock the firmware never sends. Leave it open and you get silence.

This is the same decision the dedicated board makes by grounding pin 12 of the
chip. Running a wire from the `SCK` header pin to `GND` does the same job if
you would rather not solder the jumper.

#### Back: set the four mode jumpers

<table>
<tr>
<td width="46%"><img src="images/PCM5102Back.png" width="100%"></td>
<td>

Four three-pad jumpers, `H1 L` to `H4 L`, each selecting **H** (3.3 V) or
**L** (ground) for one mode pin. They are **not** set at the factory — all four
arrive bare, and an unset mode pin floats.

| Jumper | Pin | Set to | Gives |
|--------|-----|--------|-------|
| 1 | FLT | **L** | Normal latency filter |
| 2 | DEMP | **L** | De-emphasis off |
| 3 | XSMT | **H** | **Un-muted** |
| 4 | FMT | **L** | I2S format |

Three to L, one to H. The photo shows exactly this: on jumpers 1, 2 and 4 the
solder sits on the `L` side, and on jumper 3 it sits on the `H` side.

</td>
</tr>
</table>

**Jumper 3 is the one to get right.** XSMT is the soft mute, and the DAC is
muted unless it is held high. On the dedicated board that pin is driven by
GPIO12, which the firmware raises after boot; in the module build GPIO12 has
nowhere to go, so XSMT is strapped permanently high instead and GPIO12 is left
unconnected. A module that is wired correctly but silent almost always has
jumper 3 missing or on `L`.

> If you want the firmware's soft mute to work on a module build, leave jumper
> 3 open and run a wire from hole 3 to GPIO12 instead. It is not necessary —
> all it buys you is a slightly quieter power-up.
>
> **Never wire hole 3 to GPIO12 with jumper 3 on `H`.** GPIO12 sets the flash
> voltage at power-on, and pulling it high makes the ESP32 select 1.8 V flash
> and refuse to boot. Jumper 3 must be completely open for this wire.

**OLED + rotary encoder + buttons panel.** This 9-pin module is the whole front
panel in one part: a 128 × 64 I2C OLED, a rotary encoder with a push switch,
and **Back** and **Confirm** buttons, already wired together and brought out to
a single 9-way header. **The dedicated board's SV1 header matches it pin for
pin**, so on the PCB build it is one ribbon cable and nothing else.

Its pins, in order, are silkscreened `CON SDA SCL PSH TRA TRB BAK GND VCC` on
the front and spelled out in full on the back.

These panels ship with either an SH1106 or an SSD1306 controller. Check which
you have and set the matching flag in `Software/platformio.ini`
(`-DMENU_DISPLAY_SH1106`, the default, or `-DMENU_DISPLAY_SSD1306`). A panel
that lights up but shows a scrambled or offset image is almost always the wrong
flag rather than a wiring fault.

### Wiring

<p align="center"><img src="images/ModuleWiring.svg" width="100%"></p>

The diagram shows the complete self-contained build, with the 12 V supply,
buck module and amplifier described in
[Power, and driving real speakers](#power-and-driving-real-speakers). The tables
below list the same connections. Everything is a direct pin-to-pin connection.

**DAC — GY-PCM5102A**

| DevKit | Module | Note |
|--------|--------|------|
| GPIO4 | `BCK` | I2S bit clock |
| GPIO19 | `LCK` | I2S word clock |
| GPIO18 | `DIN` | I2S data |
| 5V | `VIN` | 5 V, not 3.3 V — see below |
| GND | `GND` | |
| GND | `SCK` | Only if you did not bridge the front-side SCK jumper — see above |

**Feed the DAC module 5 V.** It will run from anything between 3.3 V and 5 V,
but its two on-board regulators only regulate with headroom: from 3.3 V they
simply pass the ESP32's rail through, noise and all. From 5 V they give the DAC
its own clean 3.3 V, the module-build equivalent of `U1`/`U4` on the dedicated
board. The I2S inputs stay 3.3 V logic either way. In the 12 V build, take the
5 V from the buck module's output; on USB power, from the DevKit's `5V` pin.

**Front panel — OLED + encoder module**

| DevKit | Module pin | Labelled |
|--------|-----------|----------|
| GPIO13 | 1 | `CON` — Confirm |
| GPIO14 | 2 | `SDA` |
| GPIO27 | 3 | `SCL` |
| GPIO26 | 4 | `PSH` — encoder push |
| GPIO25 | 5 | `TRA` — encoder A |
| GPIO33 | 6 | `TRB` — encoder B |
| GPIO32 | 7 | `BAK` — Back |
| GND | 8 | `GND` |
| 3V3 | 9 | `VCC` |

**Optional**

| DevKit | To | Note |
|--------|----|------|
| GPIO2 | — | Status LED; already on the DevKit, nothing to wire |
| GPIO21 | WS2812B `DIN` | RGB transport indicator. Omit it and the firmware simply drives a pin nothing is listening to |
| GPIO12 | DAC hole 3 (`XSMT`) | Soft mute, for a pop-free start (dashed in the diagram). **Jumper 3 must then be open**, never on `H` — see [Back: set the four mode jumpers](#back-set-the-four-mode-jumpers) |

### External components

The modules do not cover quite everything. Four resistors turn them into the
equivalent of the dedicated board: a voltage divider on each audio channel.

**No pull-ups are needed.** Back (GPIO32), Confirm (GPIO13) and the encoder's
switch and phases (GPIO26, 25, 33) are all ordinary pins, and the firmware
enables their internal pull-ups; the I2C bus is pulled up on the OLED panel
itself.

#### Voltage dividers on the audio output — strongly recommended

The PCM5102A puts out about **2.1 Vrms** at full scale, which is far hotter
than a consumer line input expects. The dedicated board attenuates it before
it reaches the connector; on a module build you add the same divider
externally, one per channel:

```
  DAC L out ----[ 1k8 ]----+---- line out L
                           |
                         [ 560 ]
                           |
                          GND          (and the same again for R)
```

| Component | Value | Per |
|-----------|-------|-----|
| Series | 1.8 kΩ | Each channel |
| Shunt to ground | 560 Ω | Each channel |

The module's own 470 Ω output resistor sits in series with the 1.8 kΩ, so
the divider works out at 560 / (470 + 1800 + 560) ≈ 0.2, about **−14 dB**.
That brings full scale down to roughly **0.4 Vrms** with a source impedance of
about 450 Ω — the same resistors, and the same level, as `R2`/`R9`/`R12` and
`R3`/`R10`/`R11` on the dedicated board. Any pair in the same ratio works;
2.2 kΩ and 680 Ω is the obvious alternative.

Take the signal from the module's `L` and `R` pads rather than the 3.5 mm jack,
keep the ground of the divider common with the module's `G` pads, and run the
tap out to your amplifier or socket.

**Why it matters, by what you are driving:**

| Driving | Without the divider |
|---------|--------------------|
| TDA7379 amplifier | Clips badly. Its gain is fixed and high, and 2.1 Vrms into it will be distorted long before the radio's volume control reaches the top of its range |
| Active speakers / hi-fi line input | Usable, but hot: you will be working in the bottom few steps of both volume controls, and the top of the radio's range will be unpleasant |
| Headphones direct | Do not. The PCM5102A is not a headphone driver, with or without the divider |

The dedicated board puts a 470 Ω / 2.2 nF reconstruction filter ahead of the
divider. The breakout has its own output network, including that 470 Ω, so
there is nothing to add there — the divider is about level, not filtering.

### Power, and driving real speakers

The simplest build needs no power module at all: plug the DevKit into a USB
supply and take the audio from the DAC's 3.5 mm jack into active speakers.

For a self-contained radio with its own speakers, run the whole thing from one
12 V supply:

<table>
<tr>
<td width="50%"><img src="images/12V5VBuckConverter.png" width="100%"></td>
<td width="50%"><img src="images/TDA7379Amplifier.png" width="100%"></td>
</tr>
<tr>
<td><b>12 V → 5 V buck module</b><br>fixed-output, ~4.7 µH inductor</td>
<td><b>TDA7379 amplifier</b><br>stereo bridge-tied</td>
</tr>
</table>

**Buck converter.** A small fixed 5 V synchronous step-down module — input
`+`/`−` at one end, output `+`/`−` at the other. Anything rated 1 A or more is
ample. Its 5 V output goes to the DevKit's `5V` pin, which is an input as well
as an output, and to the DAC module's `VIN`. This is the module equivalent of
U5 and L1 on the dedicated board.

**TDA7379 amplifier.** A stereo bridge-tied amplifier that runs directly from
the same 12 V, so no second supply is needed. Its `L`/`GND`/`R` pads take the
line output from the DAC, and its `+`/`−` pairs drive one speaker each.

> **Both amplifier outputs are bridged: neither speaker terminal is ground.**
> Connecting either one to the supply ground, or to the other channel, will
> damage the amplifier. Keep the four speaker wires separate.

The module's gain is fixed and high, so with a line-level input the radio will
reach full output well before volume 100 and will clip above that. Set the
volume by ear, then store a sensible level with **System → Save Config** so it
comes back that way after a reboot.

## The dedicated board

A single 70.5 × 56 mm two-layer board carrying everything but the display,
encoder and buttons, which live on a loom so they can be mounted in an
enclosure front panel.

<p align="center"><img src="images/InternetRadioPCBV0.5.png" width="80%"><br>
<em>The dedicated board, revision V0.5</em></p>

```
  12 V in ──▶ D1 ──▶ MC34063A buck ──▶ 5 V ──┬──▶ AMS1117-3.3  ──▶ 3V3ESP ──▶ ESP32-WROOM-32
  (J3 pin 1)   reverse-     + L1 100uH       │                                      │
               polarity                      ├──▶ ME6211C33 LDO ──▶ 3V3D   ──▶ PCM5102A  I2S
                                             │                                digital   ◀──┘
  5 V aux out (J4) ◀─────────────────────────├──▶ ME6211C33 LDO ──▶ 3V3A   ──▶ PCM5102A
                                             │                                analog + charge pump
                                             └──▶ WS2812B RGB indicator             │
                                                                                    ▼
  SV1 ──▶ OLED (I2C) + rotary encoder + 2 buttons            RC filter + attenuator ──▶ J2 line out
  SV2 ──▶ 3.3 V USB-serial, for the first flash only
```

Three separate 3.3 V rails — one for the ESP32, one for the DAC's digital side
and one for its analog side and charge pump — keep the radio's switching noise
out of the audio. The output of the DAC passes through a 470 Ω / 2.2 nF
reconstruction filter and a resistive attenuator, and leaves on a 3-pin JST PH
at roughly 0.4 Vrms: a **line-level output for an amplifier or active speakers**,
not a headphone drive.

Full detail, including the bill of materials, is in
[Hardware/README.md](Hardware/README.md).

### Pin assignment

| Function | ESP32 GPIO | Net | Goes to |
|----------|-----------|-----|---------|
| I2S bit clock | 4 | `BCK` | PCM5102A pin 13 |
| I2S word clock | 19 | `LRCK` | PCM5102A pin 15 |
| I2S data | 18 | `DIN` | PCM5102A pin 14 |
| DAC soft mute | 12 | `XSMT` | PCM5102A pin 17, GPIO12 internal pull-down |
| I2C data | 14 | `SDA` | SV1 pin 2 — OLED |
| I2C clock | 27 | `SCL` | SV1 pin 3 — OLED |
| Encoder A | 25 | `ENC_A` | SV1 pin 5 |
| Encoder B | 33 | `ENC_B` | SV1 pin 6 |
| Encoder button | 26 | `ENC_BTN` | SV1 pin 4 |
| Confirm button | 13 | `BTN_CONF` | SV1 pin 1 |
| Back button | 32 | `BTN_BACK` | SV1 pin 7, internal pull-up |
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

1. **Get the hardware together** — either wire up the three modules as in
   [Two ways to build it](#two-ways-to-build-it), or have the board made and
   populate it from the bill of materials in
   [Hardware/README.md](Hardware/README.md).
2. **Connect the display, audio and power** — see
   [USER_MANUAL.md §2](USER_MANUAL.md#2-what-you-need) and
   [§3](USER_MANUAL.md#3-connecting-it-up).
3. **Flash the firmware and the filesystem image.** On a DevKit that is a USB
   cable and `pio run -t upload` followed by `pio run -t uploadfs`. The
   dedicated board has no USB interface and no auto-reset circuit, so its first
   flash needs the BOOT and EN test pads —
   [Hardware/README.md §8](Hardware/README.md#8-bring-up-and-first-flash) gives
   the sequence.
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
