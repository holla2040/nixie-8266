# nixie-8266 — IN-14 Nixie Clock on ESP8266 (NTP)

Replacing the original PIC microcontroller on the **6-tube IN-14 nixie clock kit** by
**[Peter J. Jensen, LLC — tubeclock.com](https://www.tubeclock.com/)** with a **Wemos D1 mini
(ESP8266)** that gets time from **NTP** and drives the existing **HV5622** high-voltage drivers.
(Full attribution in [Credits](#credits).)

## Why: the calibration this removes

**Original kit — crystal timekeeping, manual calibration.** The stock clock counts time from a
16 MHz crystal that the manual notes can run up to **±0.005% fast or slow**, so it drifts. The
manual's *Setting Group 4 (Time Adjustment)* compensates by hand:

1. Sync to a reference (e.g. `time.gov`) and let the clock run **at least a couple of days**.
2. Record how many seconds it gained or lost.
3. Compute a correction factor — `CF = 3100 − (65536000 × seconds_fast ÷ test_seconds)`.
4. Enter `CF ÷ 64` on the middle two nixies and the remainder on the right two, via the buttons.

It's a multi-day, iterative tune that only *reduces* drift — it never eliminates it.

**After the ESP8266 swap — NTP, nothing to calibrate.** The Wemos pulls time from NTP over
Wi-Fi and re-syncs continuously, so the display stays accurate to a fraction of a second
**indefinitely**, with DST handled automatically. The correction factor, the multi-day
measurement, and the button-tuning are all **gone**.

The kit's microcontroller is socketed and the 180 V supply is self-oscillating (MCU-independent),
so the swap is low-risk and fully reversible — you only unplug a chip.

> ⚠️ **Lethal voltage.** The board generates **180 V DC** whenever 12 V is plugged in,
> independent of the MCU. Do all wiring with power removed; HV caps hold charge.

---

## Contents

| Path | What it is |
|------|------------|
| **[PLAN.html](PLAN.html)** | Full engineering write-up: feasibility, gotchas, control interface, IN-14 pinout, BOM, wiring, firmware, and `arduino-cli` workflow. **Start here.** |
| [NixieClock/NixieClock.ino](NixieClock/NixieClock.ino) | ESP8266 firmware — NTP + 64-bit shift-out + walk-a-bit channel discovery + **OTA** updates. Verified compiling. |
| [NixieClock/Makefile](NixieClock/Makefile) | Build / flash / OTA via `arduino-cli` (builds into `/tmp`). |
| [docs/](docs/) | Every datasheet and the extracted schematic the analysis relied on — see [docs/README.md](docs/README.md). |

### Documents ([docs/](docs/))

- [Kit assembly manual](docs/Kit_Manual_IN14.pdf) — the kit's circuit description, parts list, and schematic
- [HV5622 driver datasheet](docs/HV5522-30-22-30_datasheet_Supertex.pdf) — the `VIH = VDD − 2 V` threshold and control pins
- [PIC16F630/676 datasheet (DS40039C)](docs/PIC16F630-676_DS40039C_Microchip.pdf) — the stock 14-pin MCU
- [IN-14 original Reflector datasheet](docs/IN-14_Reflector_original_datasheet.pdf) + [mirror](docs/IN-14_datasheet_elektronicastynus.pdf) — authoritative tube pinout

### Schematics

- **[Kit schematic (hi-res)](docs/IN-14_kit_schematic_hires.png)** — the manual's schematic page, extracted/rotated/upscaled for reading. Source of the control-interface and daisy-chain mapping.
- **[Alternate design](docs/alternate-design.png)** — a separate ground-up ESP-based nixie design (ESP12 + HV5622 + IN-tubes, NixieNet/SMD project). Not this kit, but a useful reference for the same ESP-drives-HV5622 concept.

---

## Interconnects: ESP8266 ↔ PIC socket ↔ HV5622

The Wemos drives the drivers **directly** — its 3.3 V GPIOs into the 5 V HV5622 logic — and gets
power from a **12 V → 5 V buck**. All five HV5622 control nets are reached at the **vacated 14-pin
PIC socket** — find them there with a continuity meter (socket pin → HV5622 control pin). A
74HCT125 level shifter is an **optional fallback** (dashed below), not part of the base build.

```mermaid
flowchart LR
    subgraph PWR["Power"]
        WALL["12 V wall adapter"]
        BUCK["12 V → 5 V buck<br/>(MP1584 / LM2596)"]
        WALL -->|"post-fuse 12 V"| BUCK
    end

    subgraph ESP["Wemos D1 mini · 3.3 V logic"]
        D7["D7 / GPIO13 — DATA"]
        D5["D5 / GPIO14 — CLK"]
        D6["D6 / GPIO12 — /LE"]
        D1["D1 / GPIO5 — /BL"]
        V5["5V pin"]
        EGND["GND"]
    end

    BUCK -->|"5 V"| V5

    subgraph SOCK["Vacated 14-pin PIC socket"]
        P1["pin 1 — VDD / board 5 V"]
        P14["pin 14 — VSS / GND"]
        SDAT["DATA_IN net"]
        SCLK["CLOCK net"]
        SLE["/LE net"]
        SBL["/BL net"]
        SPOL["/POL net — tie to 5 V"]
    end

    D7 -->|"3.3 V direct"| SDAT
    D5 -->|"3.3 V direct"| SCLK
    D6 -->|"3.3 V direct"| SLE
    D1 -->|"3.3 V direct"| SBL

    P1 --> SPOL

    OPT["Optional fallback: 74HCT125 buffer · Vcc = board 5 V<br/>splice inline on DATA/CLK/LE/BL only if digits glitch"]
    ESP -.->|"3.3 → 5 V"| OPT
    OPT -.-> SOCK

    subgraph DRV["On-board HV5622 drivers (via socket traces)"]
        U1["U1 MASTER<br/>DIn 27 · CLK 23 · /LE 26 · /BL 28 · /POL 22"]
        U2["U2 SLAVE<br/>DIn 27 · CLK 23 · /LE 26 · /BL 28 · /POL 22"]
        U1 -->|"DOut 18 → AUX_A → DIn 27"| U2
    end

    SDAT --> U1
    SCLK --> U1
    SCLK --> U2
    SLE --> U1
    SLE --> U2
    SBL --> U1
    SBL --> U2
    SPOL --> U1
    SPOL --> U2

    EGND === P14

    subgraph HV["High-voltage (untouched, self-oscillating)"]
        BOOST["180 V boost supply"]
        TUBES["6 × IN-14 tubes<br/>anode → 33k → 180 V"]
        BOOST --> TUBES
    end

    U1 -.->|"open-drain cathode sink"| TUBES
    U2 -.->|"open-drain cathode sink"| TUBES

    style OPT stroke-dasharray:5 5
```

**Notes**

- **Direct 3.3 V drive is the base build.** HV5622 `VIH ≈ VDD − 2 V`; at the board's ~5.1 V rail
  that's ≈ 3.0–3.1 V, and the Wemos drives ≈ 3.2–3.3 V — a thin (~0.1–0.3 V) but usually adequate
  margin, so no level shifter is fitted by default.
- **Optional fallback:** if digits are intermittent or wrong, splice a **74HCT125** inline on
  DATA/CLK/LE/BL (Vcc = board 5 V rail, socket pin 1; tie each `/OE` low) to convert 3.3 V → a clean 5 V.
- The buck's 5 V powers **only** the Wemos; the board's existing 5 V rail powers the HV5622 logic.
  They share **ground**.
- `/POL` is tied **high** (5 V) for normal, non-inverted output. `/BL` is high for full
  brightness, or PWM it for dimming.
- Shift length is **64 bits** (2 × HV5622, U1 then U2). Data is captured on the **falling**
  clock edge; `/LE` high latches the shift register to the outputs.

---

## Build, flash, and OTA

Requires `arduino-cli` with the `esp8266:esp8266` core. From the `NixieClock/` directory:

```sh
make core      # one-time: install the esp8266 board package
make compile   # build (artifacts go to /tmp/NixieClock-build)
make flash PORT=/dev/ttyUSB0   # first flash over USB
make monitor PORT=/dev/ttyUSB0 # serial monitor (needed for walk-a-bit)

# after the first USB flash, update wirelessly:
make ota                       # uses nixie-clock.local
make ota OTA_HOST=192.168.1.50 # or by IP if mDNS .local doesn't resolve
```

`make help` lists all targets.

---

## The one thing you must do on your board

The firmware ships with `bitMap[6][10]` (tube × digit → bit position) **unpopulated** — that
routing is board-specific copper the schematic draws as unlabeled wires, so it can't be read
off the page. Discover it once:

1. Set `#define WALK_A_BIT 1` in `NixieClock.ino`, flash over USB, open `make monitor`.
2. It lights one channel per second and prints its number; record which tube/digit lights.
3. Fill `bitMap[6][10]`, set `WALK_A_BIT 0`, set your Wi-Fi SSID/pass and `MY_TZ`, reflash.

See [PLAN.html](PLAN.html) §6 for the alternative (power-off continuity trace) and the
[IN-14 pinout](docs/IN-14_Reflector_original_datasheet.pdf) it uses.

---

## Credits

Original **6-tube IN-14 nixie clock kit** designed and sold by **Peter J. Jensen, LLC** (Ann
Arbor, MI) — **[tubeclock.com](https://www.tubeclock.com/)**, © 2006–2007. All hardware credit
(PCB, high-voltage supply, HV5622 driver design, the original PIC firmware) belongs to the
original designer; this project only swaps the kit's microcontroller for an ESP8266 and supplies
new firmware. The original assembly manual is included at
[docs/Kit_Manual_IN14.pdf](docs/Kit_Manual_IN14.pdf).

## References

- HV5622 (Supertex/Microchip), PIC16F630/676 (Microchip DS40039C), IN-14 (Reflector) — see [docs/](docs/)
- [Alternate ESP/HV5622 design](docs/alternate-design.png) (NixieNet/SMD project)
- Reference firmware projects: gpeter62/ESP_UniClock, Charlio99/NixiFi, elkayem/ESP_NIXIE

*Verify every pin assignment on your own board with a meter before applying power.*
