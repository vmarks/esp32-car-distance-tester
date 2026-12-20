# ESP32 Car Distance Tester

A DIY reference display for low-speed driving: front following distance,
left/right blind-spot panels, and rear approaching-vehicle warning — shown
on an old Android tablet in the browser. No wires through the firewall.

> **This is a reference instrument, not a driver-assistance system.** It is
> not ACC, not collision avoidance, and not a factory blind-spot monitor.
> Always shoulder-check before changing lanes. Never connect it to brakes
> or throttle.

## How it works

| Node | Hardware | Role |
| --- | --- | --- |
| Front node (front grille) | Benewake TF02-Pro LiDAR + ESP32-C3 | Measures distance to the vehicle ahead; runs a WiFi access point (`CarDistance`) and serves the dashboard web page at `192.168.4.1` |
| Rear node (trunk) | 2× Benewake TFmini Plus (rear bumper corners) + Hi-Link HLK-LD2451 24 GHz radar (rear centre) + ESP32-S3 | Blind-spot distance on both sides; rear approaching-vehicle distance/speed/angle; POSTs to the front node at 10 Hz |
| Display (dashboard) | Any old Android tablet | Joins the `CarDistance` hotspot, opens the page in Chrome — that is the instrument |

The dashboard shows a large front-distance readout with closing speed and
TTC, left/right blind-spot panels (yellow < 3 m, red < 1.5 m), and a rear
warning bar (yellow < 40 m, red < 15 m or time-to-catch < 3 s), with
WebAudio beeps. Stale data turns grey and says so — failures are visible,
never silent.

Two WS2812B LED strips on the left/right A-pillars mirror the warnings in
peripheral vision: blind spot < 3 m yellow, < 1.5 m red solid; fast rear
approach flashing red on that side; front distance < 2 m both strips
flash red. No data / no vehicle = off.

## Why these sensors

- **TF02-Pro** (front): IP65, −20…60 °C, UART, usable ~10–20 m on real car
  rears in daylight.
- **TFmini Plus** (blind spot): IP65, −20…60 °C, narrow ~3.6° beam, ±5 cm
  accuracy. Do not substitute TFmini-S or TF-Luna — neither is waterproof.
- **HLK-LD2451** (rear warning): 24 GHz FMCW, up to ~100 m, ±15°, reports
  distance/speed/angle for up to 5 moving targets. It only sees moving
  targets and its cone misses a car already beside your rear quarter —
  which is exactly what the TFmini Plus pair covers. The two complement
  each other; neither replaces a shoulder check.

## Firmware

Arduino IDE, ESP32 core 3.x. Front node needs the **Adafruit NeoPixel**
library (Library Manager) for the A-pillar LED strips; everything else is
bundled (`WiFi`, `WebServer`, `HTTPClient`). Note the core's built-in
`neopixelWrite()` only drives a single pixel — it cannot run a strip.

- [`firmware/front-node/front-node.ino`](firmware/front-node/front-node.ino)
  — flash to the ESP32-C3 (board: *ESP32C3 Dev Module*). Change `AP_PASS`.
- [`firmware/rear-node/rear-node.ino`](firmware/rear-node/rear-node.ino)
  — flash to the ESP32-S3 (board: *ESP32S3 Dev Module*). Same SSID/password.

Wiring summary: TFmini Plus left = Serial1 (GPIO16/17), right = Serial2
(GPIO18/21), LD2451 = UART0 remapped to GPIO4/5. LED strips: left data =
front-node GPIO4, right data = GPIO5, each through a 330 Ω resistor, 5 V/GND
from the front buck. Everything runs on 5 V from ignition-switched 12 V →
2 A fuse → 12 V→5 V buck converters.

One protocol quirk worth knowing: the LD2451 direction byte is `0x01` for
approaching targets on real hardware, opposite to Hi-Link's V1.03 protocol
document (verified against the ESPHome `ld2451` driver).

## Build guide

Full illustrated build guide (Chinese, 21 pages) with shopping list, wiring,
mounting, calibration, road-test sequence and troubleshooting:
[`docs/build-guide-zh.html`](docs/build-guide-zh.html) (download and open in a browser; PDF edition in Releases) or [`docs/build-guide-en.html`](docs/build-guide-en.html)

## Status

Design and firmware complete; bench and road validation in progress.
Sensor ordering and in-car installation are the next steps. Issues and
build reports welcome.

## License

MIT — see [LICENSE](LICENSE).

---

# ESP32 车距测试仪（中文简介）

低速/排队场景的 DIY 参考仪表：前方车距 + 左右盲点 + 后方来车预警，
用旧 Android 平板浏览器当显示屏，全车只有一个 WiFi 热点，不用穿防火墙拉线。

- 前节点：TF02-Pro + ESP32-C3，开热点 `CarDistance` 并托管仪表盘网页
- 后节点：左右 TFmini Plus（盲点）+ HLK-LD2451 毫米波雷达（后方来车）
  + ESP32-S3，10 Hz 上报
- 完整拼装指南（21 页中文 PDF）：[`docs/build-guide-zh.html`](docs/build-guide-zh.html) (download and open in a browser; PDF edition in Releases)

**边界先说清：这是参考显示，不是 ACC、不是防撞系统、不是原厂盲点监测。
变道前仍然必须扭头看。**
