# Reference docs — IN-14 Nixie Clock → ESP8266 conversion

Every source document the analysis in [`../PLAN.html`](../PLAN.html) relied on, collected
here so the plan is self-contained and verifiable.

| File | What it is | Used for |
|------|------------|----------|
| `Kit_Manual_IN14.pdf` | Peter J. Jensen / tubeclock.com **6-tube IN-14 kit assembly manual** (v1.1) — circuit description, parts list, schematic, user instructions | Primary source: board architecture, self-oscillating 180 V supply, 5 V shunt rail (R1 1k + D10 5.1 V), socketed MCU, two HV5622 drivers |
| `IN-14_kit_schematic_hires.png` | The manual's schematic page, extracted at native resolution, rotated upright and upscaled | Reading the HV5622 control pinout, the daisy-chain (U1.DataOut → AUX_A → U2.DataIn), tube cathode labels (K0–K9 + ANODE), and confirming the digit→channel wiring is unlabeled point-to-point |
| `HV5522-30-22-30_datasheet_Supertex.pdf` | Supertex datasheet covering **HV5522 / HV5530 / HV5622 / HV5630** 32-channel serial→parallel HV drivers | The make-or-break spec: `VDD` operating range, **`VIH = VDD − 2 V`** (→ 3.0 V threshold at 5 V VDD, the 3.3 V-drive gotcha), control-pin functions (DataIn 27, Clock 23, /LE 26, /BL 28, /POL 22, DataOut 18), 220 V output rating, function table, falling-edge data capture |
| `PIC16F630-676_DS40039C_Microchip.pdf` | Microchip **DS40039C** — datasheet for the kit's 14-pin MCU (the "40039c" link in the manual) | Confirming the stock microcontroller is the 14-pin PIC16F630/676 (matches the 14-pin DIP socket), so it is removable/socketed |
| `IN-14_Reflector_original_datasheet.pdf` | Original **Reflector factory (Soviet) ИН-14 datasheet** | Authoritative IN-14 pinout table (pin 1 = anode, pins 3–11 = digits 1–9, pin 12 = 0, pins 2/13 = decimal points; clockwise from arrow) |
| `IN-14_datasheet_elektronicastynus.pdf` | Mirror of the IN-14 datasheet with the original Reflector scan + English notes | Cross-check of the IN-14 pinout against the original |
| `alternate-design.png` | Schematic of a separate ground-up ESP-based nixie clock (ESP12 + HV5622 + IN-tubes, NixieNet/SMD project) | Reference for the same ESP-drives-HV5622 concept; **not** this kit |

## Key numbers pulled from these docs

- **HV5622 logic threshold:** `VIH = VDD − 2 V`. Board runs HV5622 at 5 V → 3.0 V high threshold;
  Wemos drives 3.3 V → use a **74HCT125** buffer for margin.
- **Stock 5 V rail capacity:** R1 = 1 kΩ shunt ≈ 7 mA → cannot power the ESP (needs a 12 V→5 V buck).
- **HV supply:** self-oscillating, MCU-independent → survives removing the PIC.
- **Shift length:** 2 × HV5622 = **64 bits** per frame, U1 then U2 in the chain.
- **IN-14:** sequential cathodes; arrow = pin 1 = anode = orientation reference.

## Reference, not this kit

`alternate-design.png` is a separate ground-up ESP-based nixie clock (the NixieNet / SMD Nixie
Clock Instructable — ESP12 + HV5622). It is kept as a design reference for the same
ESP-drives-HV5622 approach and was **not** used to derive this kit's mapping.
