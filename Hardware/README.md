# Internet Radio — Hardware

KiCad 10 design for the dedicated Internet Radio board. Everything except the
display, the rotary encoder and the two front-panel buttons is on one PCB; those
four parts live on a loom so they can be mounted in an enclosure.

> This board is **optional**. The same firmware runs on an ESP32 DevKit wired
> to a PCM5102A breakout and a combined OLED/encoder panel — see
> [Two ways to build it](../README.md#two-ways-to-build-it). The board exists
> to make that arrangement tidy and to give the DAC its own supply rails; it is
> deliberately a superset of the module build, and its SV1 header matches the
> OLED/encoder panel pin for pin.

<p align="center"><img src="../images/InternetRadioPCBV0.5.png" width="80%"><br>
<em>Revision V0.5 — the prototype layout</em></p>

| | |
|---|---|
| **Schematic** | `InternetRadio.kicad_sch` (single sheet, A3) |
| **Layout** | `InternetRadio.kicad_pcb` |
| **Project** | `InternetRadio.kicad_pro` |
| **Board size** | 70.5 × 56.0 mm, rectangular |
| **Stack-up** | 2 layers, 1.6 mm, GND pour on both sides |
| **Mounting** | 4 × M3 (3.2 mm), 3.5 mm in from each corner, 63.5 × 49.0 mm centres |
| **Footprints** | Mostly 0805 and SOT; the smallest pitch is the PCM5102A's TSSOP-20 at 0.65 mm |

The local footprint library is declared in `fp-lib-table` as
`NixieClockMaster`, carried over from an earlier project of the same author's.
`InternetRadio-backups/` holds KiCad's own autosave archives and can be ignored.

---

## Contents

1. [Block diagram](#1-block-diagram)
2. [Power](#2-power)
3. [Controller](#3-controller)
4. [Audio](#4-audio)
5. [Indicators](#5-indicators)
6. [Connectors and test points](#6-connectors-and-test-points)
7. [Bill of materials](#7-bill-of-materials)
8. [Bring-up and first flash](#8-bring-up-and-first-flash)
9. [Design notes and known constraints](#9-design-notes-and-known-constraints)

---

## 1. Block diagram

```
                          ┌──────────────┐
        J3.1  12 V ──▶ D1 │  MC34063AD   │   L1 100uH
              in      SS14│  step-down   ├───^^^^^──┬──▶ 5V rail
                      ────┤  R1 0R22 Isc │          │
                          │  R5/R6 f/b   │   D2 SS14│
                          └──────┬───────┘   catch ─┴── GND
        J4.1  5 V aux out ◀─────────────────────────────┤ 5V rail
                                                        │
                                                        │
         ┌──────────────────────────────┬───────────────┼──────────────┐
         │                              │               │              │
   ┌─────▼──────┐              ┌────────▼──────┐  ┌─────▼───────┐  ┌───▼────┐
   │ AMS1117-3.3│              │ ME6211C33 (U4)│  │ME6211C33(U1)│  │WS2812B │
   │    (U2)    │              │               │  │             │  │  (D4)  │
   └─────┬──────┘              └───────┬───────┘  └──────┬──────┘  └───▲────┘
       3V3ESP                        3V3D              3V3A            │
         │                             │                 │             │
   ┌─────▼────────────┐          ┌─────▼─────────────────▼─────┐       │
   │ ESP32-WROOM-32   │   I2S    │        PCM5102A (U3)        │       │
   │      (U6)        ├─────────▶│  SCK=GND  FMT/FLT/DEMP=GND  │       │
   │                  │  BCK     │                             │       │
   │           GPIO21 ├──────────┼─────────────────────────────┘       │
   │                  │  LRCK    │                                     │
   │           GPIO2  ├──▶ D5    │  DIN     XSMT ◀── GPIO12 (pd)       │
   └───┬─────────┬────┘  status  └──────────────┬──────────────────────┘
       │         │       LED                    │ OUTL / OUTR
       │         │                       ┌──────▼──────────────────┐
     SV2       SV1                       │ 470R + 2.2nF filter,    │
   serial   OLED / encoder /             │ 1k8 : 560R attenuator   │
   (3V3)    buttons  (3V3ESP             └──────────┬──────────────┘
            via R13/C28 filter)                     │
                                                    ▼
                                            J2  line out L / GND / R
```

---

## 2. Power

### 2.1 Input

`J3` is a keyed 2-pin JST XH (2.5 mm) and is the board's only power input:

| J3 pin | Net | Use |
|--------|-----|-----|
| 1 | `PWR_INPUT` | Unregulated **12 V** in; the on-board buck makes the 5 V |
| 2 | `GND` | Ground |

`D1` (SS14) sits between `PWR_INPUT` and the `VIN` rail, giving reverse-polarity
protection at the cost of about 0.45 V. There is no 5 V input: earlier
revisions had one on the power header, and it has been replaced by the 5 V
*output* on `J4` (§2.5).

The practical input range on pin 1 is roughly **7 V to 15 V**. The lower end
is set by wanting useful step-down headroom; the upper end by the 16 V rating
of `C2` on the `VIN` rail, not by the MC34063 itself, which would take 40 V.

### 2.2 The 5 V buck

`U5` is an MC34063AD in the textbook step-down configuration:

| Part | Value | Role |
|------|-------|------|
| R1 | 0.22 Ω, 1206 | Peak current sense — sets the switch current limit to roughly 1.4 A |
| C7 | 330 pF | Oscillator timing capacitor |
| L1 | 100 µH, 10.4 × 10.4 mm shielded | Output inductor |
| D2 | SS14 | Catch diode |
| R5 / R6 | 3 kΩ / 1 kΩ | Feedback divider — 1.25 V × (1 + 3k/1k) = **5.0 V** |
| C22, C3, C23, C1, C4, C5 | 220 µF, 220 µF, 100 nF × 4 | Output bulk and decoupling |
| C2, C24, C6 | 220 µF 16 V, 10 µF, 100 nF | Input bulk and decoupling |

The MC34063 is an old, slow part running at tens of kHz. It is adequate here
because the 5 V rail only ever feeds linear regulators and the WS2812B, and
the audio path is two LDOs away from it — but it is the noisiest thing on the
board, and the layout keeps its loop (U5 → L1 → C22 → D2) tight for that
reason.

### 2.3 The three 3.3 V rails

| Rail | Regulator | Package | Feeds | Local decoupling |
|------|-----------|---------|-------|------------------|
| `3V3ESP` | U2, AMS1117-3.3 | SOT-223 | ESP32-WROOM-32, EN pull-up, serial header, and (through R13) the OLED and encoder on SV1 | C11, C25 (220 µF), C15 (100 nF); C26 (100 nF) right at the module's VDD pin |
| `3V3D` | U4, ME6211C33M5 | SOT-23-5 | PCM5102A DVDD (pin 20) | C9 (10 µF), C14 (0.1 µF) |
| `3V3A` | U1, ME6211C33M5 | SOT-23-5 | PCM5102A AVDD (pin 8) and CPVDD (pin 1) | C8, C17 (10 µF), C13, C19 (0.1 µF) |

Splitting the DAC's analog and digital supplies off from the ESP32's is the
single most important decision in the power design. The ESP32 draws current in
hard bursts whenever the radio transmits, and sharing a rail with the DAC puts
that straight into the audio. Both ME6211s have their CE pin tied to their
input, so they are permanently enabled.

The AMS1117 is the part that gets warm: it drops 1.7 V, and the ESP32 averages
something like 120 mA with peaks beyond 250 mA while transmitting. Budget for
a few hundred milliwatts in its tab and keep the copper pour underneath it
intact.

### 2.4 Display supply filter

The OLED is fed from `3V3ESP` through a small RC filter rather than directly:
`R13` (4.7 Ω, 1206) in series, with `C28` (47 µF, 1206) to ground right at SV1
pin 9. An OLED scans its rows a few thousand times a second, so its supply
current pulses in the audio band; this filter (corner about 1 kHz) keeps most
of those pulses off the ESP32's rail and so away from the 5 V rail that feeds
the DAC's regulators. The drop across R13 is under 0.15 V at the display's
usual 20–30 mA.

`C28` should be a 10 V X5R/X7R part: ceramic capacitors lose much of their
value under DC bias, and a 6.3 V 47 µF part is worth only 15–20 µF at 3.3 V.

### 2.5 5 V auxiliary output

`J4` (2-pin JST XH, pin 1 `5V`, pin 2 `GND`) brings the 5 V rail out for an
accessory. It comes straight off the buck converter's output with no fuse or
filter, so keep it to about **200 mA**: the MC34063 runs out of headroom at
around 0.6 A in total and the board itself can take 250–450 mA. Anything
drawing current in sharp pulses — motors, relays, more LEDs — puts that noise
onto the rail that feeds the DAC's regulators.

> **J3 and J4 use the same connector.** A 12 V lead plugged into J4 by mistake
> puts 12 V on the 5 V rail and will destroy the ME6211 regulators (6.5 V
> maximum), the WS2812B and probably more. Label the leads, or fit J4 only when
> it is needed.

### 2.6 Rail test points

Five 2.0 × 2.0 mm pads let you check every rail without probing a component:

| Pad | Rail | Expected |
|-----|------|----------|
| W1 | `VIN` | Input minus the D1 drop, so ≈ 11.5 V from a 12 V supply |
| W5 | `5V` | 5.0 V |
| W3 | `3V3ESP` | 3.3 V |
| W2 | `3V3D` | 3.3 V |
| W4 | `3V3A` | 3.3 V |

---

## 3. Controller

`U6` is an **ESP32-WROOM-32** module: dual-core Xtensa LX6 at 240 MHz, 4 MB
flash, no PSRAM. A WROVER module with PSRAM is pin-compatible and gives the
firmware a 256 KB stream buffer instead of 32 KB — see the commented-out
`BOARD_HAS_PSRAM` flag in `Software/platformio.ini`.

A keepout zone in the layout holds the ground pour and all routing away from
the module's PCB antenna, which overhangs the right-hand edge of the board.
**Keep that area clear of metal in the enclosure too**, or the radio's range
will suffer.

Reset and boot:

- `R7` (10 kΩ) pulls `EN` up to `3V3ESP`, with `C27` (1 µF) to ground for a
  power-on reset delay.
- `TP1` (`EN`) and `TP2` (`BOOT`, GPIO0) are brought out as test pads. There is
  **no USB interface and no auto-reset circuit** on the board, so the first
  flash is a manual operation — see §8.

The back button is on GPIO32, and like the confirm button and the encoder it
uses the ESP32's internal pull-up, so none of the SV1 inputs has an external
resistor. If a button ever proves noisy on a long cable to the front panel, a
100 nF capacitor from that line to GND at the panel end is the simplest cure.

### ESP32 pin usage

| Module pad | GPIO | Net | Function |
|-----------|------|-----|----------|
| 3 | EN | `EN` | Reset, pulled up by R7 |
| 8 | 32 | `BTN_BACK` | Back button (internal pull-up) |
| 9 | 33 | `ENC_B` | Encoder B |
| 10 | 25 | `ENC_A` | Encoder A |
| 11 | 26 | `ENC_BTN` | Encoder push |
| 12 | 27 | `SCL` | I2C clock |
| 13 | 14 | `SDA` | I2C data |
| 14 | 12 | `XSMT` | DAC soft mute (internal pull-down; strapping pin, never pull high) |
| 16 | 13 | `BTN_CONF` | Confirm button |
| 24 | 2 | `BUILTIN_LED` | Status LED D5 |
| 25 | 0 | `BOOT` | Boot select, TP2 |
| 26 | 4 | `BCK` | I2S bit clock |
| 30 | 18 | `DIN` | I2S data |
| 31 | 19 | `LRCK` | I2S word clock |
| 33 | 21 | `LED_DATA` | WS2812B data |
| 34 | 3 | `RXD` | UART0 receive |
| 35 | 1 | `TXD` | UART0 transmit |

Everything else on the module — including the flash pins on pads 17–22 — is
left unconnected. GPIO35, GPIO15, GPIO16, GPIO17, GPIO5, GPIO22, GPIO23 and
GPIO34 are free, and brought nowhere, if you want to extend the design.

---

## 4. Audio

`U3` is a **PCM5102A**, a 2.1 Vrms stereo DAC that needs no configuration
registers — its mode pins are simply strapped:

| Pin | Name | Strapped to | Meaning |
|-----|------|-------------|---------|
| 10 | DEMP | GND | De-emphasis off |
| 11 | FLT | GND | Normal latency filter |
| 12 | SCK | GND | **No external master clock** — the internal PLL derives everything from BCK |
| 16 | FMT | GND | I2S format |
| 17 | XSMT | GPIO12 (internal pull-down) | Soft mute, pulled down so the DAC comes up muted |

Grounding SCK is what lets the ESP32 drive the DAC with three wires instead of
four. GPIO12's internal pull-down, which is on from reset, holds XSMT low, so the
DAC is silent from power-on until `initializeAudioOutput()` drives GPIO12 high;
that keeps the boot-time noise off the output. XSMT has no internal pull of
its own (it is a plain Schmitt-trigger input), so GPIO12 is what defines it;
no external resistor is needed. GPIO12 is the flash-voltage strapping pin, so
nothing may pull XSMT high at power-on.

`C12` (2.2 µF) is the charge-pump flying capacitor across CAPP/CAPM, and `C10`
(2.2 µF) holds the negative rail it generates at VNEG. `C16`/`C18` decouple the
internal LDO output on pin 18. None of these are optional.

### Output network

Per channel, from the DAC pin to the connector:

```
  OUTL (pin 6) ──[ R2 470R ]──┬──[ R9 1k8 ]──┬──▶ J2 pin 1   (left)
                              │              │
                        C21 2.2nF      R12 560R
                              │              │
                             GND            GND
```

- **R2/C21 (and R3/C20)** form a first-order reconstruction filter with a
  corner around 150 kHz, cleaning up the DAC's out-of-band content.
- **R9/R12 (and R10/R11)** form the attenuator. R2 is in series with R9 at
  audio frequencies, so the division is 560 / (470 + 1800 + 560) ≈ 0.2, about
  −14 dB. The PCM5102A's 2.1 Vrms full scale therefore arrives at the
  connector at roughly **0.4 Vrms** — just enough to drive a TDA7379-class
  amplifier (26 dB gain) to full power on 12 V, and a sensible line level for
  other amplifier inputs.
- The source impedance at J2 is around **450 Ω**. This is a **line output
  only** — it will not drive headphones or a passive speaker to any useful
  volume. Connect it to active speakers or an amplifier.

`J2` pin 1 is left, pin 2 is ground, pin 3 is right — the same order as the
`IN L / GND / R` pads on common TDA7379 amplifier boards.

---

## 5. Indicators

| Ref | Part | Driven by | Meaning |
|-----|------|-----------|---------|
| D3 | LED, 0805, R4 10 kΩ to `3V3ESP` | Always on with power | Power present |
| D5 | LED, 0805, R8 10 kΩ from GPIO2 | Firmware, active **high** | Boot / stopped / playing / resyncing, by flash pattern |
| D4 | WS2812B, 5050 | GPIO21 serial data | Red stopped, green playing http, blue playing https |

The 10 kΩ series resistors are deliberate: they give a couple of hundred
microamps, which with a modern high-efficiency LED is a clearly visible
indicator rather than a spotlight. Swap them for something smaller if you want
them brighter.

`D5` is wired anode-to-GPIO, so `LED_ON_LEVEL` in `Software/include/Defs.h`
must stay `HIGH` for this board.

The WS2812B runs from the 5 V rail with `C4` (100 nF) beside it, but is clocked
by the ESP32's 3.3 V logic. That is below the part's nominal 0.7 × VDD input
threshold and works reliably in practice with a single LED and a short track,
but it is the one place in the design that relies on a part behaving better
than its datasheet promises. If a board ever proves flaky here, run the WS2812B
from 3V3ESP instead — it dims slightly and the threshold problem disappears.
The firmware keeps the brightness low anyway (`RGB_LED_LEVEL` in
`RgbLedManager.h`).

---

## 6. Connectors and test points

### SV1 — display, encoder and buttons (1 × 9, 2.54 mm)

The whole front panel arrives on this one header.

| Pin | Net | Connect to |
|-----|-----|------------|
| 1 | `BTN_CONF` | Confirm button, other side to GND |
| 2 | `SDA` | OLED SDA |
| 3 | `SCL` | OLED SCL |
| 4 | `ENC_BTN` | Encoder push switch, other side to GND |
| 5 | `ENC_A` | Encoder output A (CLK) |
| 6 | `ENC_B` | Encoder output B (DT) |
| 7 | `BTN_BACK` | Back button, other side to GND |
| 8 | `GND` | Common ground for the display, encoder and both buttons |
| 9 | `3V3ESP` via R13 | 3.3 V for the display and the encoder, through the RC filter of §2.4 |

All switch inputs are active low. The encoder's common pin goes to GND (pin 8),
not to 3.3 V.

### SV2 — serial (1 × 4, 2.54 mm)

| Pin | Net | Connect to a 3.3 V USB-serial adapter |
|-----|-----|---------------------------------------|
| 1 | `GND` | GND |
| 2 | `3V3ESP` | **Leave disconnected** when the board has its own supply |
| 3 | `RXD` | The adapter's **TX** |
| 4 | `TXD` | The adapter's **RX** |

Pin 2 is the output of the AMS1117, not an input to it. Feeding 3.3 V in here
will run the ESP32 but not the DAC, whose rails come off the 5 V side — and
back-driving the regulator is not something to do on purpose. Power the board
from J3 and use the adapter for data only.

**The adapter must be 3.3 V logic.** A 5 V one will damage the module.

### J2 — audio out (JST PH, 3-pin, 2.0 mm)

| Pin | Signal |
|-----|--------|
| 1 | Left, ≈ 0.4 Vrms, ≈ 450 Ω source |
| 2 | Ground |
| 3 | Right, same |

### J3 — power in (JST XH, 2-pin, 2.5 mm)

Pin 1 is +12 V, pin 2 is ground. See [§2.1](#21-input).

### J4 — 5 V auxiliary out (JST XH, 2-pin, 2.5 mm)

Pin 1 is +5 V, pin 2 is ground. An output only — see [§2.5](#25-5-v-auxiliary-output).

### Test points

| Ref | Net | Use |
|-----|-----|-----|
| TP1 | `EN` | Pull to GND to reset |
| TP2 | `BOOT` | Hold at GND across a reset to enter the serial bootloader |
| TP3 | `TXD` | Serial transmit, for a scope or a second adapter |
| TP4 | `RXD` | Serial receive |
| TP5 | `3V3` | 3V3ESP |
| TP6 | `G` | Ground — the return for TP1 and TP2 |
| W1–W5 | rail pads | See [§2.6](#26-rail-test-points) |

---

## 7. Bill of materials

73 placements, of which 4 are mounting holes and 11 are test pads.

### Integrated circuits and semiconductors

| Ref | Part | Package | Notes |
|-----|------|---------|-------|
| U6 | ESP32-WROOM-32 | module | WROVER (with PSRAM) is a drop-in alternative |
| U3 | PCM5102A | TSSOP-20, 0.65 mm | Stereo I2S DAC |
| U5 | MC34063AD | SOIC-8 | Step-down controller |
| U2 | AMS1117-3.3 | SOT-223 | 3V3ESP |
| U1, U4 | ME6211C33M5 | SOT-23-5 | 3V3A, 3V3D |
| D1, D2 | SS14 | SMA | Schottky, 40 V / 1 A |
| D3, D5 | LED | 0805 | Power and status |
| D4 | WS2812B | PLCC-4, 5.0 × 5.0 mm | Addressable RGB |

### Passives

| Ref | Value | Package | Function |
|-----|-------|---------|----------|
| L1 | 100 µH | 10.4 × 10.4 × 4.8 mm shielded | Buck inductor, needs ≥ 1.5 A saturation rating (peak switch current is about 1.4 A) |
| R1 | 0.22 Ω | 1206 | Buck current sense |
| R2, R3 | 470 Ω | 0805 | Output filter series |
| R5 | 3 kΩ | 0805 | Buck feedback upper |
| R6 | 1 kΩ | 0805 | Buck feedback lower |
| R9, R10 | 1.8 kΩ | 0805 | Output attenuator series |
| R11, R12 | 560 Ω | 0805 | Output attenuator shunt |
| R4, R8 | 10 kΩ | 0805 | LED series (power, status) |
| R7 | 10 kΩ | 0805 | EN pull-up |
| R13 | 4.7 Ω | 1206 | OLED supply filter, series |
| C2 | 220 µF 16 V | SMD electrolytic 6.3 × 7.7 | VIN bulk |
| C3 | 220 µF 16 V | SMD electrolytic 6.3 × 5.4 | 5 V bulk |
| C11, C22, C25 | 220 µF 6.3 V | SMD electrolytic 6.3 × 5.4 | 5 V and 3V3ESP bulk |
| C8, C9, C16, C17, C24 | 10 µF | 1206 | Rail decoupling, DAC LDO output |
| C10, C12 | 2.2 µF | 0805 | DAC VNEG and charge-pump flying cap |
| C27 | 1 µF | 0805 | EN reset delay |
| C28 | 47 µF 10 V X5R/X7R | 1206 | OLED supply filter, at SV1 pin 9 |
| C1, C6, C15, C23, C26 | 100 nF | 0805 | Supply decoupling |
| C4, C5, C13, C14, C18, C19 | 100 nF | 0805 | Supply decoupling (marked `0.1` in the schematic) |
| C20, C21 | 2.2 nF | 0805 | Output reconstruction filter |
| C7 | 330 pF | 0805 | MC34063 timing |

> In the schematic, capacitor values written without a unit are microfarads:
> `0.1` means 100 nF and `10` means 10 µF.

### Connectors and mechanical

| Ref | Part |
|-----|------|
| SV1 | 1 × 9 pin header, 2.54 mm, vertical |
| SV2 | 1 × 4 pin header, 2.54 mm |
| J2 | JST PH, 3-pin vertical, B3B-PH-K |
| J3, J4 | JST XH, 2-pin vertical, B2B-XH-A |
| TP1–TP6 | 1.5 mm test pads (no part to fit) |
| W1–W5 | 2.0 × 2.0 mm test pads (no part to fit) |
| H1–H4 | M3 mounting holes, 3.2 mm |

### Off board, on the loom to SV1

| Part | Notes |
|------|-------|
| OLED module | 128 × 64, I2C, SH1106 (1.3") or SSD1306 (0.96" / 2.42") — the controller is selected at compile time, see `Software/platformio.ini` |
| Rotary encoder | Incremental, with push switch, common to GND |
| 2 × momentary push buttons | Confirm and Back, each to GND |

---

## 8. Bring-up and first flash

Do this in order. Stop at the first step that gives a wrong number.

**1. Before power.** Check for shorts to ground at W1, W5, W3, W2 and W4.
Check the orientation of D1, D2, the three electrolytics and U3 pin 1.

**2. Power rails, no module needed.** Apply the input from a current-limited
supply set to around 200 mA and measure:

| Pad | Expect |
|-----|--------|
| W1 | input − 0.45 V |
| W5 | 5.0 V ± 0.2 V |
| W3, W2, W4 | 3.3 V ± 0.1 V |

D3 should be lit. If W5 is wrong, check R5/R6 and the L1/D2 loop; if it is
absent, check D1's orientation.

**3. Serial adapter.** Connect a **3.3 V** USB-serial adapter to SV2: its GND
to pin 1, its TX to pin 3, its RX to pin 4. Leave SV2 pin 2 unconnected.

**4. Enter the bootloader.** With the board powered:

1. Short TP2 (`BOOT`) to TP6 (`G`) and hold.
2. Briefly short TP1 (`EN`) to TP6, then release TP1.
3. Release TP2.

A pair of flying leads with a push button on each is worth making up if you
expect to do this more than once.

**5. Flash.**

```bash
cd Software
pio run --target upload      # firmware
pio run --target uploadfs    # web pages and default data — do not skip this
```

Repeat step 4 before each upload.

**6. Confirm.** Open `pio device monitor` at 115200. The status LED should
flash rapidly during boot, the display should show a splash screen and a short
jingle should play through the audio output — that one jingle proves the whole
audio chain, from the I2S pins through the DAC and the attenuator to J2.

**7. Check I2C if the display stays dark.** Once the radio is on the network,
`http://<ip>/utils/scanI2C` reports the addresses it can see on SDA/SCL. A
128 × 64 OLED normally answers at 0x3C.

From here, everything else is firmware: see
[../USER_MANUAL.md](../USER_MANUAL.md). Later firmware and filesystem images
go on over WiFi from `/update` and `/updatefs`, so the test pads are a
first-flash tool only.

---

## 9. Design notes and known constraints

- **No USB and no auto-reset.** Deliberate — the board is meant to be flashed
  once and then updated over the air. The cost is the manual BOOT/EN dance in
  §8.
- **12 V input only.** There is no 5 V or USB power input; J4 is a 5 V
  *output*. J3 and J4 are the same connector type, so a misplugged 12 V lead
  can reach the 5 V rail — see [§2.5](#25-5-v-auxiliary-output).
- **The AMS1117 is the thermal limit.** It is a linear regulator dropping
  1.7 V into the ESP32's transmit bursts. There is no heatsinking beyond the
  pour under its tab.
- **The MC34063 is a slow, inefficient converter** by modern standards. It is
  here because it is cheap, forgiving and far enough from the audio to not
  matter. A modern synchronous buck module would be a straight improvement if
  you are respinning the board.
- **The antenna keepout has to be respected by the enclosure**, not just the
  PCB.
- **The WS2812B is driven at 3.3 V from a 5 V supply** — see [§5](#5-indicators).
- **The audio output is line level, about 0.4 Vrms from about 450 Ω** — see
  [§4](#4-audio). It expects an amplifier.
- **This design has not been tested against any safety, EMC or radio
  standard**, and carries no warranty. It is a hobby board. Treat the
  mains-side of whatever power supply you feed it with as the part that needs
  to be a certified product.

---

## License

The hardware design in this directory and the firmware in `../Software` are
covered by a single Attribution-NonCommercial license — see
[`../LICENSE`](../LICENSE) for the full text. Manufacturing boards from this
design for sale requires a separate written license. The design is provided as
is, with no warranty and no claim of conformity with any standard.

Copyright (c) 2025-2026 Ian Sparkes. All rights reserved.
