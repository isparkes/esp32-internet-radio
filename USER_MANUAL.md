# Internet Radio — User Manual

**Firmware version:** INR-ESP32 1.0.1.0

This manual covers the radio as a whole: putting the hardware together,
connecting it, and then living with it day to day. If you only want to operate
a radio someone else has built, start at [§4](#4-first-power-on).

---

## Contents

**Building and connecting**

1. [Overview](#1-overview)
2. [What you need](#2-what-you-need)
3. [Connecting it up](#3-connecting-it-up)
4. [First power-on](#4-first-power-on)
5. [Connecting to WiFi](#5-connecting-to-wifi)

**Using it**

6. [Physical controls](#6-physical-controls)
7. [The status screen](#7-the-status-screen)
8. [Info pages](#8-info-pages)
9. [The menu](#9-the-menu)
10. [Playing stations](#10-playing-stations)
11. [Volume and balance](#11-volume-and-balance)
12. [Web interface](#12-web-interface)
13. [Managing stations](#13-managing-stations)
14. [Saving settings](#14-saving-settings)
15. [Display blanking](#15-display-blanking)
16. [The indicator lights](#16-the-indicator-lights)

**Maintenance**

17. [Firmware updates](#17-firmware-updates)
18. [Factory reset](#18-factory-reset)
19. [Troubleshooting](#19-troubleshooting)
20. [Specifications](#20-specifications)

---

## 1. Overview

The radio streams internet radio stations over WiFi and plays them through a
PCM5102A I2S DAC. A 128x64 OLED display with a rotary encoder and two buttons
gives local control; a web interface served by the radio itself does the same
job from a phone or computer, and is the easier place to manage the station
list.

Everything — stations, WiFi credentials, volume, balance and the rest — is held
on the radio itself. No account, app or cloud service is involved.

Physically it is one circuit board, 70.5 × 56 mm, plus a small loom to the
display, encoder and buttons so those can be mounted on an enclosure front
panel. The board produces a **line-level audio output**, so it needs an
amplifier or active speakers; it will not drive headphones or a passive speaker
directly.

---

## 2. What you need

There are two ways to build the radio, and the firmware is the same for both:

- **From off-the-shelf modules** — an ESP32 DevKit, a PCM5102A breakout and a
  combined OLED/encoder panel, plus five resistors and a few solder jumpers on
  the DAC. No custom PCB, no fine-pitch soldering. The modules, their jumper
  settings and their wiring are documented in
  [README.md](README.md#two-ways-to-build-it); the rest of this manual applies
  unchanged once it is wired.
- **On the dedicated PCB** — tidier, with separate supply rails for the audio.
  That is the build the rest of this section describes.

### 2.1 The radio itself

| Item | Notes |
|------|-------|
| The assembled board | See [Hardware/README.md](Hardware/README.md) for the bill of materials and assembly |
| OLED display | 128 × 64, I2C. A 1.3" SH1106 panel is what the stock firmware is built for; 0.96" and 2.42" SSD1306 panels work with a one-line change in `Software/platformio.ini`. The combined OLED/encoder/button panel shown in [README.md](README.md#the-modules) matches the SV1 header pin for pin and covers the next three rows of this table on its own |
| Rotary encoder | Incremental, with a push switch |
| 2 push buttons | Confirm and Back |
| A short loom | Nine wires from the board's SV1 header out to the panel parts |

### 2.2 Power

**12 V DC**, 500 mA or better, into the power connector J3. The board's own
converter makes the 5 V, and the input is protected against reverse polarity.
Anything from about 7 V to 15 V will do. The board has no 5 V or USB power
input.

### 2.3 Audio

Active (powered) speakers, or an amplifier with a line input. The radio puts
out roughly 0.4 Vrms per channel — ordinary line level — on a 3-pin JST
connector.

### 2.4 For the first flash only

A **3.3 V** USB-to-serial adapter. The board has no USB socket; it is designed
to be programmed once over serial and updated over WiFi thereafter. A 5 V
adapter will damage the ESP32 module.

---

## 3. Connecting it up

Four connections: keyed JST plugs for power (J3) and audio (J2), and 2.54 mm
pin headers for the front panel (SV1) and serial (SV2). A fifth, J4, is an
optional 5 V output. (Building from modules instead? The
wiring is in [README.md](README.md#wiring) — then pick this manual up again at
[§4](#4-first-power-on).)

### Power — J3 (JST XH, 2-pin)

| Pin | Connect |
|-----|---------|
| 1 | +12 V |
| 2 | Ground |

### 5 V out — J4 (JST XH, 2-pin, optional)

Pin 1 is +5 V and pin 2 is ground, for a small accessory drawing up to about
200 mA. It is an **output**: never connect a power supply here. J4 is the same
connector as J3, so make sure the 12 V lead goes into J3 — 12 V into J4 will
destroy the board.

### Audio — J2 (JST PH, 3-pin)

| Pin | Connect |
|-----|---------|
| 1 | Left channel |
| 2 | Ground / screen |
| 3 | Right channel |

This is the same order as the `IN L / GND / R` pads on the common TDA7379
amplifier boards, so a straight three-wire lead works. For a 3.5 mm socket,
wire tip = pin 1, ring = pin 3, sleeve = pin 2.

### Display, encoder and buttons — SV1

All nine front-panel wires are on this one header.

| Pin | Connect to |
|-----|------------|
| 1 | Confirm button — other side of the button to pin 8 |
| 2 | OLED SDA |
| 3 | OLED SCL |
| 4 | Encoder push switch — other side to pin 8 |
| 5 | Encoder A (often labelled CLK) |
| 6 | Encoder B (often labelled DT) |
| 7 | Back button — other side of the button to pin 8 |
| 8 | Ground: OLED GND, the encoder's common pin, and one side of both buttons |
| 9 | 3.3 V (filtered on the board): OLED VCC, and the encoder's VCC if the module you have wants one |

Every switch pulls its pin down to ground; nothing needs a resistor fitted
outside the board.

### Serial — SV2

Only needed for the very first flash. Connect your 3.3 V adapter's GND to pin
1, its **TX** to pin 3 and its **RX** to pin 4. Leave pin 2 alone — that is the
board's own 3.3 V, not an input.

### Enclosure note

The ESP32's antenna is the zig-zag track along one edge of the module. Keep
metal away from it, and do not mount the board inside a metal box unless you
are prepared for a much shorter range.

---

## 4. First power-on

Connect power. The status LED flashes rapidly while the radio boots, a splash
screen appears on the display, and a short startup jingle plays through the
speakers — if you hear the jingle, the audio path is working end to end.

The display then settles on the status screen ([§7](#7-the-status-screen)) —
or, if it has no network to join, on the WiFi hunt described in
[§5.1](#51-it-looks-for-a-network-by-itself).

If this is a freshly assembled board that has never been programmed, nothing
will happen at all: it needs its firmware and its filesystem image first. That
procedure is in [Hardware/README.md §8](Hardware/README.md#8-bring-up-and-first-flash).

---

## 5. Connecting to WiFi

The radio is **2.4 GHz only**. That is a limitation of the ESP32's radio; a
5 GHz network will never appear in any of the lists below.

### 5.1 It looks for a network by itself

Out of the box the radio has no WiFi credentials, and a radio with no network
has nothing to play, so it goes looking for one. If it cannot get online within
about twenty seconds of starting up — at first switch-on, or on any later boot
where the stored network is not there — it puts the status screen aside and
alternates between two methods until one of them works:

- **Waiting for WPS**, for about a minute. The display asks you to press the
  WPS button on your router. Press it and the radio joins without you typing
  anything at all.
- **Running the setup portal**, for about two minutes. The display shows the
  name of the WiFi network the radio is offering — **ESP32-xxxxxx**, where the
  last six characters come from its MAC address — and the address to browse to,
  normally `192.168.4.1`.

Each screen counts down to the next switch, and the pair repeat for as long as
it takes. The times are approximate; the radio is not timing you to the second.

Open the setup page and the countdown stops: the display changes to *Portal in
use — enter WiFi details on your device*, and the portal stays up for as long as
you need rather than closing halfway through a password. Pick your network from
the list, type the password and save.

If the list is empty or your network is missing, press **Rescan** and give it a
few seconds. The page shows the result of the *previous* scan, so a second press
— or a reload — is sometimes what makes a network appear.

### 5.2 Starting a method yourself

You can also start any of these from the menu, under **WiFi**
([§9](#9-the-menu)), which is how to move the radio to a different network
while it is still happily connected to the old one.

**Captive portal (works with any router)**

1. Menu → **WiFi** → **Access Point**.
2. The display flashes the portal address, normally `192.168.4.1`.
3. On your phone or computer, join the open WiFi network named **ESP32-xxxxxx**
   (the last six characters are taken from the radio's MAC address).
4. A setup page should open by itself. If it does not, browse to
   `http://192.168.4.1`.
5. Choose your network from the list, enter the password and save.

**WPS**

1. Menu → **WiFi** → **Connect WPS**.
2. The display asks you to press the WPS button on your router; do so within
   two minutes.

**SmartConfig**

1. Menu → **WiFi** → **SmartConfig**.
2. Use the Espressif ESP-Touch app on a phone that is already on the target
   network, and send the credentials from there.

**Typing them in**

Menu → **WiFi** → **Enter SSID** and **Enter Password** use the on-screen
string editor ([§9.3](#93-text-settings)). Slow, but it needs nothing else to
hand. **Scan WiFi** saves half the typing: it lists the networks in range under
*-- Scanned Networks --*, and picking one fills the SSID in for you, leaving
only the password to type. When both are entered, choose **Reconnect Prev** to
connect.

Once connected, the radio registers itself on the network as
`ESP32-xxxxxx.local`, and remembers the credentials for next time.

### 5.3 Check it worked

Press the **Back** button on the status screen: the first info page shows the
radio's IP address ([§8](#8-info-pages)). If it shows one, you are online.

---

## 6. Physical controls

| Control | On the status screen | In the menu |
|---------|----------------------|-------------|
| **Rotary encoder** (turn) | Volume up/down | Move through the list, change the value being edited |
| **Encoder button** (click) | Open the menu | Select the highlighted item |
| **Confirm button** | Start/stop playing | Select item, save the value being edited |
| **Back button** | Show the info pages ([§8](#8-info-pages)) | Go up one level; at the top level, return to the status screen |

The menu returns to the status screen by itself after 10 seconds without input,
so the radio never sits in a half-finished menu.

---

## 7. The status screen

This is the default display. From top to bottom:

- **INet Radio** title bar
- A **play, stop or resync icon**, with the matching word beside it:
  - *Playing* — audio is streaming
  - *Stopped* — nothing is playing
  - *Resyncing* — the stream dropped and the radio is reconnecting by itself
- **Volume** bar — the current volume, 0 to 100
- **Buffer** bar — how full the stream buffer is. A healthy stream sits near
  full; a bar that keeps dipping towards empty means the network is struggling
  ([§19](#19-troubleshooting))
- **Song title** — scrolls along the bottom when the station sends track
  information. When nothing is playing it reads `[Press Enc for Menu]`

---

## 8. Info pages

Pressing **Back** on the status screen brings up a set of detail pages over the
top of it. Each press moves on to the next page, and the overlay disappears
three seconds after the last press. Once it has gone, the next press starts
again at System Info.

**Holding the Back button down keeps the page up.** The three-second countdown
is suspended for as long as the button is held — and the display will not blank
either — so you can read a page at your own pace, and it only starts counting
down once you let go. Note that the press that starts the hold still counts as
a press, so holding the button parks you on the page *after* the one that was
showing.

The four pages are:

| Page | Shows |
|------|-------|
| **System Info** | IP address, free heap, streams played, frames decoded, total play time |
| **WiFi Info** | SSID, IP, gateway, signal strength in dBm and percent, MAC address. When offline it shows the configured SSID instead, whether credentials are stored, and the WiFi-at-start setting |
| **Station Info** | Station name, its position in the list, the stream URL over two lines, playback state and buffer fill |
| **Build Info** | Firmware version, build date and time, sketch size against the available partition, flash size and CPU clock, ESP-IDF version |

---

## 9. The menu

Click the **encoder button** on the status screen to open the menu. Turn the
encoder to move, click the encoder or press **Confirm** to select, press
**Back** to go up a level.

```
Main Menu
  ├─ Stations        — the station list; selecting one plays it
  ├─ Audio
  │   ├─ Play            — start the selected station
  │   ├─ Stop            — stop playing
  │   ├─ Balance (0=mid) — stereo balance, -100 (left) to +100 (right)
  │   └─ Play at Start   — start playing by itself after a boot
  ├─ WiFi
  │   ├─ Disconnect WiFi — shown when connected
  │   ├─ Reconnect Prev  — shown when credentials are stored
  │   ├─ Connect WPS     — WPS push-button pairing
  │   ├─ SmartConfig     — ESP-Touch pairing
  │   ├─ Access Point    — start the captive portal
  │   ├─ Scan WiFi       — list the networks in range, pick one to set the SSID
  │   ├─ Enter SSID      — type a network name
  │   └─ Enter Password  — type a password
  └─ System
      ├─ Restart Device  — reboot
      ├─ Save Config     — write settings to flash (§14)
      ├─ WiFi at Start   — connect to the stored network on boot
      ├─ Blank (0=off)   — display blanking timeout in minutes (§15)
      └─ Reset WiFi      — forget the stored credentials (asks first)
```

*Reset WiFi* opens a short confirmation menu — **No - cancel** or
**Yes - reset** — so a mis-click cannot wipe your credentials.

The WiFi entries change with the situation — *Disconnect WiFi* only appears
while connected, for instance — so the menu will not always look identical.
Debug builds carry one extra item, **Debug 10m**, which turns on serial logging
for ten minutes.

### 9.1 Toggle settings

*Play at Start* and *WiFi at Start* are ON/OFF settings. Turn the encoder to
pick the option, press **Confirm** to keep it, **Back** to leave it alone.

### 9.2 Number settings

*Balance* and *Blank* are numbers. Turn the encoder to change the value,
**Confirm** to save it, **Back** to cancel.

### 9.3 Text settings

*Enter SSID* and *Enter Password* use a character picker: turn the encoder to
choose a character, click the **encoder button** to add it, press **Back** to
delete the character before the cursor, and **Confirm** to finish. Pressing
**Back** on an empty entry cancels.

---

## 10. Playing stations

- **From the menu** — Menu → **Stations**, then pick one. It starts straight
  away and becomes the selected station.
- **From the status screen** — press **Confirm** to start or stop the station
  that is already selected.
- **From the web interface** — [§12](#12-web-interface).

The display shows up to nine stations; if the list is longer, the rest are
reachable from the web interface.

If a stream drops out, the radio shows *Resyncing* and reconnects by itself —
no action needed.

With **Play at Start** switched on, the radio starts the saved station on its
own once WiFi comes up after a boot. It gives up if WiFi has not connected
within 60 seconds, and any stop — from the menu, the web page or the Confirm
button — cancels a start that has not happened yet.

---

## 11. Volume and balance

**Volume** is set by turning the encoder on the status screen, or from the web
interface. The range is 0 to 100, two points per click of the encoder.

**Balance** shifts the sound left or right: Menu → **Audio** → **Balance**,
from -100 (full left) through 0 (centre) to +100 (full right), in steps of 5.
It only ever turns the opposite channel down, never up, so it cannot introduce
distortion. Balance is saved as soon as you confirm it.

Volume is *not* saved as you change it — see [§14](#14-saving-settings).

---

## 12. Web interface

With the radio on your network, browse to `http://ESP32-xxxxxx.local/` or to
the IP address from the System Info page ([§8](#8-info-pages)).

| Page | Address | What it does |
|------|---------|--------------|
| **Home** | `/` | Links to everything else |
| **Radio Control** | `/radio` | Play and stop stations, add and delete them, volume slider |
| **Diagnostics** | `/web/diags.html` | Uptime, total play time, memory, firmware details, partition table |
| **Firmware Update** | `/update` | Upload new firmware ([§17](#17-firmware-updates)) |

The pages fetch their data once when they load rather than polling, because
constant web traffic competes with the audio stream and makes it break up. To
see fresh numbers, reload the page.

---

## 13. Managing stations

Stations live in a list on the radio, each one a name and a stream URL. The
`/radio` page is the place to edit it:

- **Add** — type a name and the stream URL, then add. MP3 streams are
  supported, over http or https; the usual `http://…/stream.mp3` style of
  address from a station's website is what you want.
- **Delete** — remove a station from the list.
- **Play** — start any station in the list.

Changes are written to flash immediately. A radio that has never had a station
added starts with one: *Radio FFH*. The filesystem image shipped in
`Software/data/config/stations.json` seeds a fuller list than that if you flash
it.

---

## 14. Saving settings

Some settings are written to flash the moment you change them, others are only
written when you ask:

| Setting | Saved |
|---------|-------|
| Stations | Immediately |
| WiFi credentials | As soon as a connection to them succeeds |
| Balance, Blank, Play at Start | On confirming the setting |
| **Volume** | Only by **System → Save Config** |
| **Selected station** | Only by **System → Save Config** |
| **WiFi at Start** | Only by **System → Save Config** |

So the way to make the radio come up at your preferred volume on your preferred
station is: set them, then Menu → **System** → **Save Config**. The same applies
to *WiFi at Start*: it takes effect at once, but a reboot without a Save Config
brings back the old setting.

Usage statistics — total uptime and total play time — are written once an hour
and at midnight.

---

## 15. Display blanking

Menu → **System** → **Blank (0=off)** sets how many minutes of no input the
radio waits before switching the display off; 0 leaves it on permanently and 60
is the longest setting.

While blanked, the radio stops talking to the display altogether. This is
deliberate: the display's I2C traffic can otherwise be heard faintly in the
audio. Any turn of the encoder or press of a button lights it again, and that
first input only wakes the screen — it will not also press whatever happened to
be under it. Playback carries on regardless.

---

## 16. The indicator lights

There are three LEDs on the board.

**Power LED.** Lit whenever the 3.3 V rail is up. If this is dark, nothing else
in this manual will help — check the supply and the power connector.

**Status LED.** Reports what the firmware is doing:

| Pattern | Meaning |
|---------|---------|
| Rapid flash, about 8 per second | Booting |
| Dark | Stopped |
| A brief flash every 2 seconds | Playing |
| Steady flash, twice a second | Resyncing after a dropped stream |

**RGB LED.** Shows the transport at a glance:

| Colour | Meaning |
|--------|---------|
| Red | Stopped — or reconnecting, which looks the same because nothing is coming out of the DAC. The flashing status LED is what tells those two apart |
| Green | Playing an `http://` stream |
| Blue | Playing an `https://` stream |

---

## 17. Firmware updates

Browse to `/update` and upload a new firmware image (`firmware.bin`). The radio
restarts into the new firmware when the upload finishes. There are two
partitions, so an interrupted upload leaves the previous firmware intact.

The web pages and default configuration live in a separate filesystem image
(`spiffs.bin`), uploaded the same way from `/updatefs`.

Both images are produced by a PlatformIO build in `Software/` and land in
`Software/.pio/build/internet-radio/`.

Do not cut the power during an upload.

---

## 18. Factory reset

| What | How |
|------|-----|
| Forget WiFi credentials | Menu → **System** → **Reset WiFi** → **Yes - reset**, or browse to `/utils/resetwifi` |
| Reset settings to defaults | Browse to `/utils/resetoptions` |
| Erase everything, including stations | Browse to `/utils/resetall` |

After a full reset the radio comes back with no WiFi credentials and the
default station, exactly as it left the bench. It will start hunting for a
network on its own ([§5.1](#51-it-looks-for-a-network-by-itself)); there is
nothing you have to do first.

---

## 19. Troubleshooting

### Nothing happens at all

Check the power LED. If it is dark, the board is not powered: check the supply,
and check which pin of the power header you used —
pin 1 is for 5 V, pin 2 is for 12 V ([§3](#3-connecting-it-up)). If the LED is
lit but the display stays blank and no jingle plays, the board may never have
been programmed; see
[Hardware/README.md §8](Hardware/README.md#8-bring-up-and-first-flash).

### Nothing on the display, but the jingle plays

The radio is running and the problem is the display or its wiring.

- Check that the blanking timeout has not switched it off
  ([§15](#15-display-blanking)) — turn the encoder and see whether it lights.
- Check the SV1 wiring, especially that SDA and SCL have not been swapped and
  that the panel has both ground (pin 8) and 3.3 V (pin 9).
- The radio can scan the I2C bus for you at `/utils/scanI2C`. A 128 × 64 OLED
  normally answers at 0x3C. If the scan finds nothing, it is a wiring fault; if
  it finds the display, the panel may be an SSD1306 where the firmware was
  built for an SH1106, or the other way round — that is a build flag in
  `Software/platformio.ini`.

### No sound, but the display says *Playing*

- Check the volume ([§11](#11-volume-and-balance)) and the balance — a balance
  of ±100 silences one channel entirely.
- If the startup jingle plays at boot but streams do not, the problem is the
  stream rather than the audio hardware.
- If the jingle does not play either, the fault is in the audio chain: check
  the J2 wiring and that your amplifier or speakers are on the right input.
  Remember that this is a **line output** — plugging headphones straight in
  gives almost nothing.

### Sound from one channel only

Check the balance first. If balance is centred, it is the J2 wiring or the
amplifier.

### Audio breaks up, buffer bar keeps dipping

The stream is arriving more slowly than it is being played. Try a lower-bitrate
stream or a different station, move the radio closer to the access point, and
check the signal strength on the WiFi info page ([§8](#8-info-pages)).
Reloading web pages repeatedly while listening will also do it. If the signal
is weak and the radio is in a metal or foil-lined enclosure, that is the first
thing to change.

### Stuck on *Resyncing*

The station's server is unreachable or has dropped the connection. The radio
keeps trying; check the stream URL on the Station Info page
([§8](#8-info-pages)) and try another station to tell a dead stream apart from
a dead network.

### Cannot find the radio on the network

Read the IP address from the System Info page ([§8](#8-info-pages)) and use it
directly — `.local` addressing does not work on every network. If there is no
IP address, the radio is not connected: redo [§5](#5-connecting-to-wifi).

### The captive portal page does not open

Browse to `http://192.168.4.1` by hand. Some phones need mobile data turned off
before they will talk to a network that has no internet connection. Check the
display, too: if the radio has moved on to its WPS phase the portal network is
no longer there, and you need to wait for it to come back round
([§5.1](#51-it-looks-for-a-network-by-itself)).

### The portal shows no networks, or not the one you want

Press **Rescan** and wait a few seconds. The page shows the previous scan's
result, so the first press often returns the same empty list and the second
shows the networks. A reload does the same thing. Remember that the radio is
2.4 GHz only — a 5 GHz network will never appear.

### A button or the encoder does nothing

Every switch on SV1 works by pulling its pin to ground, so the usual fault is a
missing ground wire on pin 8. If the encoder counts backwards, swap pins 5 and
6. If only one button is dead, check its own pin on SV1 (Back is pin 7,
Confirm pin 1) and its solder joint at the panel.

### An info page disappears before you can read it

Hold the Back button down instead of pressing it ([§8](#8-info-pages)).

---

## 20. Specifications

| | |
|---|---|
| **Processor** | ESP32-WROOM-32, dual-core 240 MHz, 4 MB flash |
| **WiFi** | 802.11 b/g/n, **2.4 GHz only** |
| **Audio decoding** | MP3, with ICY metadata |
| **Audio output** | PCM5102A I2S DAC, stereo line level, ≈ 0.4 Vrms, ≈ 450 Ω source impedance |
| **Display** | 128 × 64 monochrome OLED over I2C, SH1106 or SSD1306 |
| **Controls** | Rotary encoder with push switch, plus Confirm and Back buttons |
| **Indicators** | Power LED, status LED, WS2812B RGB LED |
| **Power input** | 12 V DC (7–15 V, reverse-polarity protected), ≈ 500 mA; 5 V auxiliary output up to ≈ 200 mA |
| **Stations** | No fixed limit in storage; the OLED menu lists the first nine |
| **Updates** | Over WiFi, with two app partitions for rollback safety |
| **Board** | 70.5 × 56 mm, 2 layers, 4 × M3 mounting holes on 63.5 × 49 mm centres |

---

## Further reading

- [Hardware/README.md](Hardware/README.md) — circuit description, bill of
  materials, connector pinouts, assembly and bring-up
- [Software/README.md](Software/README.md) — building the firmware
- [Software/SPECIFICATION.md](Software/SPECIFICATION.md) — firmware internals
  and the full REST API

---

## License

Copyright (c) 2025-2026 Ian Sparkes. All rights reserved.

The firmware and the hardware design are covered by a single
Attribution-NonCommercial license — see [`LICENSE`](LICENSE) at the repository
root. Third-party components keep their own licenses, some of them GPL-3.0 or
LGPL; see clause 6 there.

The hardware carries no warranty and has not been tested against any safety,
EMC or radio standard.
