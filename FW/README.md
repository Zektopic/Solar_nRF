# Firmware

| Folder | What it is |
|---|---|
| `peripheral_lbs` | The sensor on the Solar_nRF board (nRF52805). The name comes from the Nordic sample it started as. |
| `solarScanner` | The receiver, on a Nordic development kit. It prints the readings for `SW/tempDashboard.py`. |
| `tests` | A check on a PC that what the sensor sends is what the scanner prints. |

> **This version has never run on a real board.** It was built, and tested in simulation. See [First test on a board](#first-test-on-a-board).

**Flash the sensor and the scanner together.** The new sensor sends a different format, which the old scanner does not know. The new scanner reads boards with old firmware too. The dashboard needs no change.

## Build

With nRF Connect SDK v3.0.2, from this folder:

```
west build -d build-sensor  -b nrf52dk/nrf52805   peripheral_lbs
west build -d build-scanner -b nrf52840dk/nrf52840 solarScanner
```

`nrf52805` is right for the Raytac module on the board. The scanner also builds for the nRF52 DK (`nrf52dk/nrf52832`). In VS Code, make a new build configuration, because an old one still looks for `prj_minimal.conf`.

If you fit the DC/DC parts L3, L4 and C18, change the one line marked in `peripheral_lbs/nrf52dk_nrf52805.overlay`. Without all three parts the chip will not run in that mode.

## What the sensor does

1. The harvester switches the board on when the capacitors reach about 3.1 V.
2. The sensor takes one fresh temperature and sends it up to three times, 0.1 s apart. It stops earlier when the supply falls below 2.6 V, but always sends once.
3. It sleeps. Every 5 s it checks the supply, and once that is above 2.9 V it measures and sends again.
4. In poor light the supply drops to about 2.4 V during the sleep and the harvester switches the board off. The next charge starts again at 1.

If the TMP112 does not answer, the board still sends its supply voltage, and the scanner says so. If Bluetooth fails, the board restarts itself after 5 s.

## Energy

Charge is what counts, because without the DC/DC parts the chip draws the same current at any supply voltage.

| Stored | Charge |
|---|---|
| About 160 uF, from 3.11 V down to 2.40 V | 114 uC |

| Used | How it adds up | Charge |
|---|---|---|
| Start-up | 10 ms (guess) at 4.2 mA | 42 uC |
| One measurement | 10 ms at 55 uA, plus the bus | 2 uC |
| One send | 3 channels x 0.376 ms at 10.5 mA = 11.8 uC, plus about 4 uC (guess) for the crystal and the CPU | 16 uC |
| Sleep | nRF 1.1 uA, TMP112 0.15 uA, R7 on the board 3 uA, harvester 0.3 uA | 5 uC every second |

So one charge pays for the start-up and three sends, with little left over. If the capacitors keep only 100 uF, it is one send.

In steady light, a full round needs about 50 uC on top of the sleep current. The simulation gives:

| Light brings in | Readings |
|---|---|
| Less than about 5 uA | One per charge, then the supply is cut off |
| 7 uA | One every 23 s |
| 10 uA | One every 10 s |
| 15 uA or more | One every 5 s |

The old firmware sent every 30 to 60 ms until the supply collapsed.

**Sources:** nRF52805 product specification for the currents (CPU from flash 4.2 mA, radio at 0 dBm 10.5 mA, both without DC/DC, sleep with RTC and crystal 1.1 uA), TMP112 datasheet SBOS473L (55 uA while converting, 0.15 uA off, 10 ms per conversion). The switching voltages are the calculated ones of the v2.0 board. 160 uF assumes that the three 100 uF capacitors keep half their value at 3 V. That, the start-up time and the 4 uC are estimates, so measure them.

## What is sent

A Bluetooth LE advertisement that cannot be connected to, from the fixed address that Nordic stored in the chip:

| Field | Bytes |
|---|---|
| Flags | `02 01 06` |
| Service data, [BTHome v2](https://bthome.io/format/) | `0A 16 D2 FC 44`, `02` + temperature, `0C` + supply voltage |
| Name | `10 09` + `Solar_Harvester` |

Temperature is a signed 16-bit number in 0.01 °C, voltage an unsigned one in mV, both low byte first.

The old firmware put the temperature under company ID 0x0059, which belongs to Nordic Semiconductor. Only member companies of the Bluetooth SIG can get such an ID. BTHome is an open format whose service number 0xFCD2 is free for anyone to use, and Home Assistant reads it without the scanner.

## Test on a PC

```
gcc -Wall -Wextra -o test_payload tests/test_payload.c && ./test_payload
```

## First test on a board

1. **Current-limited supply first:** 3.2 V into VNRF and GND, cells covered. The scanner should print a reading every 5 s.
2. **Silent board:** try the RC oscillator as described in `prj.conf`. If that works, look at the crystal and C12, C13.
3. **Charge per send:** measure the current into VNRF during start-up and one send, and compare it with the table above.
4. **On light:** the scanner prints the supply voltage with every reading. If a good charge gives only one send, lower `STOP_BELOW_MV` in `main.c` or fit C8 and C9.
