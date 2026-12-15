# ESP32 Car Distance Tester — Connection Diagram & Schematics

Matches firmware in github.com/xwj714/esp32-car-distance-tester (front-node / rear-node).
All sensor UARTs: 115200 baud, 8N1, 3.3 V TTL logic. Sensors powered from 5 V.
TX/RX always cross over: sensor TX → ESP32 RX, ESP32 TX → sensor RX.

## 1. System overview

```
 TF02-Pro            ESP32-C3 front node            Tablet (ZTE K87CA)
 (front bumper) ──UART GPIO20/21──► Wi-Fi AP "CarDistance" ──► browser 192.168.4.1
   sensor only        INSIDE cabin (glovebox area)      dashboard
   outside; cable     buck converter also inside;
   through firewall   only sensor cable crosses firewall
                                        ▲
                                        │ Wi-Fi station, POST /blindspot 10 Hz
                                   ESP32-S3 rear node (trunk)
                                     │        │         │
                              TFmini Plus L  TFmini Plus R  HLK-LD2451
                              (left blind)   (right blind)  (rear radar)
```

## 2. Front node — ESP32-C3 + TF02-Pro

```
 ESP32-C3                              TF02-Pro (4-wire, 80 cm, 1.25-4P)
 ┌──────────────┐                      ┌──────────────────┐
 │         5V ──┼─────── +5 V ─────────┤ VCC    (red)     │
 │        GND ──┼─────── GND ──────────┤ GND    (black)   │
 │  GPIO20 RX ──┼◄────── TX ───────────┤ TX/SCL (green)   │
 │  GPIO21 TX ──┼─────── RX ──────────►┤ RX/SDA (white)   │
   └──────────────┘                      └──────────────────┘
```

| TF02-Pro wire | Colour | Connects to |
|---|---|---|
| VCC | red | 5 V rail (buck output / ESP32-C3 5V pin) |
| GND | black | GND (common) |
| TX/SCL | **green** | ESP32-C3 **GPIO20** (Serial1 RX) |
| RX/SDA | **white** | ESP32-C3 **GPIO21** (Serial1 TX) |
| — | — | SDA/SCL are the alternate functions of the white/green wires, not extra pins; in UART mode wire as above |

## 2b. A-pillar LED strips (WS2812B ×2, front node)

```
 ESP32-C3 (cabin)                       WS2812B strips (8–12 px each)
 ┌──────────────┐
 │  GPIO4 ──────┼──330 Ω──► DIN  LEFT strip   (left A-pillar trim)
 │  GPIO5 ──────┼──330 Ω──► DIN  RIGHT strip  (right A-pillar trim)
 │  5V ─────────┼──────────► 5V   both strips (front buck output)
 │  GND ────────┼──────────► GND  both strips (common ground)
 └──────────────┘
```

- Colour logic mirrors the dashboard: blind spot < 3 m **yellow** solid,
  < 1.5 m **red** solid; fast rear approach (LD2451) **flashing red** on
  that side; front distance < 2 m both strips flash red; no vehicle /
  no data = off. Brightness capped in firmware (`LED_BRIGHT`) to limit
  buck load (~0.3 A per strip at the cap).
- Firmware needs the **Adafruit NeoPixel** library — the ESP32 core's
  built-in `neopixelWrite()` drives only a single pixel, not a strip.
- Mount on the A-pillar trim surface facing the driver, in the sight line
  to the mirrors. **Do not remove the trim or route wires into the side
  curtain airbag path** — surface-mount only, wires along the trim edge.
- IP65 silicone-sleeve strips preferred; cut to length at the marked
  cut points and set `LED_N` in firmware to the pixel count used.

## 3. Rear node — ESP32-S3 + 2× TFmini Plus + HLK-LD2451

```
 ESP32-S3 (trunk)
 ┌────────────────┐
 │  5V ───────────┼─── +5 V rail ──┬─ TFmini Plus L VCC (red)
 │                │                ├─ TFmini Plus R VCC (red)
 │                │                └─ LD2451 VIN
 │  GND ──────────┼─── GND ────────┬─ TFmini Plus L GND (black)
 │                │                ├─ TFmini Plus R GND (black)
 │                │                └─ LD2451 GND
 │  GPIO16 RX1 ◄──┼──── TX (green) ─── TFmini Plus LEFT
 │  GPIO17 TX1 ───┼──── RX (white) ──► TFmini Plus LEFT
 │  GPIO18 RX2 ◄──┼──── TX (green) ─── TFmini Plus RIGHT
 │  GPIO21 TX2 ───┼──── RX (white) ──► TFmini Plus RIGHT
 │  GPIO4  RX0 ◄──┼──── TX ─────────── HLK-LD2451
 │  GPIO5  TX0 ───┼──── RX ──────────► HLK-LD2451
 └────────────────┘
```

| Sensor | Sensor TX → | Sensor RX ← | Power |
|---|---|---|---|
| TFmini Plus LEFT (Serial1) | GPIO16 | GPIO17 | 5 V + GND |
| TFmini Plus RIGHT (Serial2) | GPIO18 | GPIO21 | 5 V + GND |
| HLK-LD2451 (UART0 remapped) | GPIO4 | GPIO5 | 5 V + GND |

Notes:
- Benewake wire colours (TF02-Pro and TFmini Plus): **green = sensor TX, white = sensor RX**, red = VCC, black = GND. Confirm against the label on the unit in hand.
- Remapping UART0 to GPIO4/5 can silence the USB serial monitor on some S3 boards — expected, not a fault.
- LD2451: mount vertical, pin header up, slight downward tilt, no metal in front; bare board is not waterproof — sealed box or inside rear bumper cover.
- LD2451 direction byte 0x01 = approaching on real modules (opposite of Hi-Link doc V1.03); firmware already handles this. Angle 0x80 = straight ahead; left/right sign needs bench calibration.

## 4. Power (each node)

```
 Car 12 V (ignition-switched) ──► 2 A fuse ──► 12 V→5 V buck (≥2 A) ──► 5 V rail
                                                                          ├─ ESP32 5V/VIN
                                                                          └─ all sensors VCC
 GND: buck GND = ESP32 GND = sensor GND = car chassis ground (all common)
```

| Item | Spec |
|---|---|
| Source | Ignition-switched 12 V. Front node: X1 fuse F65 (20 A, front 12 V socket circuit, confirmed — socket dies with F65 pulled; fuse is **Standard ATO**, so use a Standard ATO add-a-circuit tap + 2 A Standard fuse) — still verify 0 V after car sleeps 15–20 min before final install. Rear node: trunk 12 V socket wiring + inline 2 A fuse (F132 not reachable) |
| Protection | 2 A fuse between 12 V tap and buck input |
| Converter | 12 V → 5 V buck, ≥2 A, in waterproof box |
| Loads | ESP32 board (5V/VIN pin) + all sensors on same 5 V rail. Never feed 12 V into ESP32 or sensors |
| Bench test | Power from USB charger; no car wiring needed |
| Layout | Front node (ESP32-C3 + buck) mounts **inside the cabin** near the glovebox fuse box — dry, warm, easy Wi-Fi to tablet. Only the TF02-Pro sensor cable crosses the firewall (passenger-side grommet, slit + silicone seal), runs along the passenger inner fender in split-loom tubing, drops behind the bumper cover. Drip loop before the sensor. Rear node stays in trunk; TFmini Plus cables to rear bumper corners, LD2451 inside rear bumper cover. |

Reference aid only — not ADAS/ACC. Blind-spot and rear-approach warnings do not replace a shoulder check.
