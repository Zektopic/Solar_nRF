# Solar nRF

A small Bluetooth temperature sensor that runs on light alone, with no battery. Photodiodes (BPW34) act as tiny solar cells, a TI BQ25504 collects their energy in capacitors, and each time the capacitors are full a Raytac nRF52805 module wakes up, reads a TMP112 and sends the temperature as a Bluetooth advertisement.

| Main board | Array board |
|---|---|
| ![Main board v2.0](HW/main-board/docs/solar-nrf-main-angle.png) | ![Array board v2.0](HW/solar-array/docs/solar-nrf-array-angle.png) |

> **The v2.0 boards have never been built or measured.** They pass the KiCad 10 electrical and layout rule checks with no errors, and the exported factory files were compared with the schematic net by net. Order a small batch first and read [Check before you order](#check-before-you-order).

The hardware is a KiCad 10 remake of [Solar_nRF by PocketConcepts](https://github.com/PocketConcepts/Solar_nRF), whose boards were drawn in KiCad 8. The originals are kept unchanged in [HW/original-v1](HW/original-v1). Their README reports v1 sending every few seconds in direct sun. The firmware is not changed here.

## The boards

| | Main board | Array board |
|---|---|---|
| Size | 40 x 46.5 mm (v1: 40 x 40) | 40 x 40 mm |
| Layers | 2 | 2 |
| Light | 2 x BPW34 in series | 16 x BPW34, 4 strings of 4 |
| Schematic | [PDF](HW/main-board/docs/solar-nrf-main-schematic.pdf) | [PDF](HW/solar-array/docs/solar-nrf-array-schematic.pdf) |
| Gerbers and drills | [zip](HW/main-board/fab/solar-nrf-main-gerbers.zip) | [zip](HW/solar-array/fab/solar-nrf-array-gerbers.zip) |
| Parts list | [csv](HW/main-board/fab/solar-nrf-main-bom.csv) | [csv](HW/solar-array/fab/solar-nrf-array-bom.csv) |
| Positions | [csv](HW/main-board/fab/solar-nrf-main-positions.csv) | [csv](HW/solar-array/fab/solar-nrf-array-positions.csv) |
| Pictures | [top](HW/main-board/docs/solar-nrf-main-top.png), [bottom](HW/main-board/docs/solar-nrf-main-bottom.png) | [top](HW/solar-array/docs/solar-nrf-array-top.png), [bottom](HW/solar-array/docs/solar-nrf-array-bottom.png) |

The main board works alone in bright light. The array board plugs on top for more power. **Cut JP1 on the main board before you fit the array**, or the two cells underneath pull its voltage down.

Open `HW/main-board/solar-nrf-main.kicad_pro` or `HW/solar-array/solar-nrf-array.kicad_pro` in KiCad 10. The parts that KiCad does not have are in `HW/lib`, which both projects find by relative path, so keep the three folders side by side.

### Voltages (typical)

| What happens | v1 | v2.0 |
|---|---|---|
| Charging stops | 3.75 V | 3.32 V |
| nRF switches on | 3.63 V | 3.11 V |
| nRF switches off | 2.25 V | 2.40 V |
| Store is cut off | 2.81 V | 2.21 V |

The BQ25504 needs them in falling order from top to bottom. In v1 the store was cut off before the nRF was. The TI part is accurate to about 5 %, so 3.32 V is 3.49 V at worst, under the 3.6 V limit of the nRF and the TMP112.

### Headers

| Header | Pins, from the square pad |
|---|---|
| J11, J5 | GND (third hole of J5 is empty, it is the key) |
| J4, J10 | PV+ |
| J7 | PA3, VNRF, PA7, GND |
| J6 | SCL, VSW, GND, SDA (ATtiny bus) |
| J2 | VSW, UPDI, not used, GND |
| J13 | VNRF, P0.12, reset (P0.21), AIN3 (P0.05), P0.18, GND |
| TC1 | Tag-Connect TC2030-NL for SWD, on the back |

VNRF is the nRF supply, VSW is the supply just after the switch Q1.

### Optional parts

These places are on the board and left empty in the parts list:

- **ATtiny402** (U2, Q2, R1 to R5, R8, C19, D11): the repo has no ATtiny firmware, and a blank one would drain the store. To let it switch the nRF, also remove R6.
- **C8, C9**: two more 100 uF for longer bursts.
- **L3, L4, C18**: 10 uH, 15 nH and 1 uF for the nRF's own DC/DC converter, which roughly halves its radio current. The firmware must turn it on.

## What was wrong in v1

### Serious: can stop it working or damage it

| # | Fault in v1 | v2.0 |
|---|---|---|
| 1 | The main board's outline file for the factory is empty. The outline was drawn on another layer. | Outline is in the Gerbers |
| 2 | Charging stops at 3.75 V, but the nRF52805 and TMP112 take 3.6 V at most. | 3.32 V |
| 3 | The low-voltage divider is swapped, so the store is cut off at 2.81 V, before the nRF is told to stop at 2.25 V. | 2.21 V, below the switch-off |
| 4 | One cell is too little to start reliably: a BPW34 gives about 0.35 to 0.5 V, and the current BQ25504 datasheet asks for 0.6 V (0.7 V worst case) to start from empty. | Two cells in series |
| 5 | R7 pulls the switch Q1 to the wrong side, so with an empty store the nRF can load the harvester while it tries to start. | R7 goes to VSTOR |
| 6 | C5 (100 uF) sits after the switch and is as big as the store. At switch-on the two share their charge and the supply falls to about 1.9 V (calculated). | C5 is 4.7 uF, store is 3 x 100 uF |
| 7 | The array gives nothing as built: all its solder jumpers are open and nothing says which to close. | Fixed 4 x 4, works as built |
| 8 | Closing the array jumpers for series strings can pass the BQ25504's 3 V input limit, and 5.5 V destroys it. | No series option |
| 9 | The main board's own cell stays in parallel with the array and holds it at about 0.5 V. | JP1 separates them |
| 10 | Both boards have sockets, so they cannot plug together. J4 is also 0.25 mm off, and the array can go on reversed. | Pins on the array, on one grid, with a key pin |

### Works badly

| # | Fault in v1 | v2.0 |
|---|---|---|
| 11 | The solar input runs straight to an nRF pin and feeds the chip through it while it is off. | 2.2M and 10 nF in between |
| 12 | The BQ25504's thermal pad and one ground pin of the module are not connected. | Connected |
| 13 | The reset line reaches the programming connectors but not the nRF. | Connected to P0.21 |
| 14 | Copper and the array board sit over the antenna. The keep-out was only drawn on the silkscreen. | Real keep-out, antenna sticks out past the array |
| 15 | The two Tag-Connect footprints overlap. | One, on the back |
| 16 | The temperature sensor's bus has no pull-up resistors. | 10k each |
| 17 | 12 pF crystal capacitors for a crystal that wants about 20 pF. | 20 pF |
| 18 | 200 uF on the array hides the open-circuit voltage from the BQ25504, which looks for 0.26 s every 16 s. | Removed |
| 19 | The 3.8 V zener leaks close to the working voltage. | Removed |
| 20 | Five resistors have no value, and the parts list orders parts marked "do not fit". | All values set, list matches the board |
| 21 | 85 layout rule errors on the main board and 54 on the array, with gaps down to 0.125 mm. | 0 and 0, gaps 0.2 mm |

### Firmware, not changed here

The pins and the sensor address (0x49) still match v2.0. These are worth fixing in `FW/peripheral_lbs`:

1. **Memory bug:** `build_advertisement()` keeps a pointer to data that is gone when the function returns, so the advertisement's flags can be garbage.
2. **Slow clock:** the board has a 32.768 kHz crystal, but `prj_minimal.conf` selects the internal RC oscillator, which costs energy for calibration.
3. **Energy:** it advertises every 30 to 60 ms as connectable, with an LED button service nobody uses, and never sleeps. It runs until the supply collapses. The DC/DC converter is off, which is right unless L3, L4 and C18 are fitted.
4. **After a connection** it does not start advertising again.
5. **Company ID:** it sends 0x0059, which belongs to Nordic Semiconductor.
6. **Build:** there is only `prj_minimal.conf`, no `prj.conf`, so it has to be selected when building. The committed `build` folder (about 580 files) can go.
7. **Scanner:** `FW/solarScanner` loses the minus sign between -0.99 and -0.01 °C.

## Check before you order

1. **Print both boards 1:1** and lay the real module, inductor and cells on them. The module's pads are copied from v1 and were not checked against Raytac's drawing.
2. **Check one BPW34 with a meter in light** before you solder the rest. The + mark on the board is the anode, the positive side.
3. **Search the part numbers** at your supplier. Six have LCSC numbers, the rest have the maker's number only, and stock was not checked. ROC1 (15M) is a 5 % part.
4. **First power-up:** cut JP1 and leave the array off. Feed 1.5 V from a current-limited supply into PV+ and check that the voltage across C2 stops near 3.3 V. Close JP1 again with solder if you want to use the two cells.

How long it runs per charge, and in how much light, is still an estimate. The 100 uF capacitors keep only part of their value at 3 V.

## Folders

```
HW/main-board    KiCad 10 project, fab/ (factory files), docs/ (schematic, pictures, 3D model)
HW/solar-array   the same for the array
HW/lib           symbols, footprints and 3D models for both
HW/original-v1   the KiCad 8 boards by PocketConcepts, unchanged
FW, SW           firmware, scanner and dashboard, unchanged
```

## Credits

Original design, firmware and dashboard: [PocketConcepts](https://github.com/PocketConcepts/Solar_nRF). Neither that repository nor this one states a licence, so ask them before you reuse or sell it.
