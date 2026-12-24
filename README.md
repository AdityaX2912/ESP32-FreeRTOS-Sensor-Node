# ESP32 FreeRTOS sensor node

[![build](https://github.com/AdityaX2912/ESP32-FreeRTOS-Sensor-Node/actions/workflows/build.yml/badge.svg)](https://github.com/AdityaX2912/ESP32-FreeRTOS-Sensor-Node/actions/workflows/build.yml)

> 🚧 **In progress.** Running on an ESP32 with an SHT4x sensor, publishing over MQTT. Builds on
> Arduino-ESP32 core 2.0.17 and 3.3.5 and the unit tests pass in CI. See the milestones below.

Battery-friendly environmental node on an ESP32. It reads temperature and humidity over I2C,
publishes them over MQTT, and is built to keep running unattended: separate FreeRTOS tasks,
a task watchdog, automatic reconnects and, in later milestones, OTA updates and deep sleep.

## Architecture

```
            ┌──────────────┐  queue (newest-wins)  ┌──────────────┐   Wi-Fi / MQTT
 SHT4x ───► │  sensorTask  │ ────────────────────► │   netTask    │ ─────────────► broker
  I2C       │  core 1, p2  │                       │  core 0, p1  │
            └──────────────┘                       └──────────────┘
                     ▲  task watchdog (15 s) ── healthTask: heap + stack high-water marks
```

- **sensorTask** samples on a fixed period with `vTaskDelayUntil`, so timing doesn't drift.
- **readingQueue** holds 4 readings; if the network is down, the oldest reading is dropped so the latest one is always sent first.
- **netTask** owns Wi-Fi and MQTT; nothing else touches the network. MQTT reconnects without blocking, with exponential backoff from 1 s to 60 s.
- **Sensor faults are reported, not hidden:** a failed or out-of-range read is published with `null` values and `"err":"sensor"`, and the driver re-initialises itself.
- **Task watchdog:** every task registers with it, and the board reboots if any task stalls for 15 s. The watchdog is fed during OTA uploads.
- **lib/telemetry** holds the JSON formatting, range checks and backoff with no Arduino dependency, so it is unit-tested on a PC.

## MQTT topics

| Topic | Retained | Payload |
|---|---|---|
| `aditya/node01/telemetry` | no | `{"id":"node01","seq":42,"t":23.46,"rh":41.3,"up":210000,"rssi":-61,"heap":214000}` |
| `aditya/node01/status` | yes | `online`, or `offline` (sent by the broker as the last will) |
| `aditya/node01/boot` | yes | `{"id":"node01","fw":"0.3.0","reset":"brownout","heap":231000}` |

`seq` counts every sample, so gaps show lost messages. `reset` is the reason for the last reboot
(`power_on`, `brownout`, `task_watchdog`, `panic`...), which makes crash loops visible from the broker.

## Hardware

| Part | Connection |
|---|---|
| ESP32 DevKit (esp32dev) | |
| SHT40 / SHT41 breakout | SDA → GPIO 21, SCL → GPIO 22, 3V3, GND |

## Build and flash

`cp include/config.example.h include/config.h` and fill in your Wi-Fi and MQTT details. `config.h` is git-ignored.

**PlatformIO**

```bash
pio run -t upload && pio device monitor
pio test -e native          # unit tests, run on your PC
```

**Arduino IDE or arduino-cli** (core 2.x or 3.x)

```bash
tools/make_sketch.sh build/esp32node      # makes a normal sketch folder
arduino-cli compile -b esp32:esp32:esp32 build/esp32node
```

Then open `build/esp32node` in the Arduino IDE, or upload with `arduino-cli upload`.

**Watch the readings arrive**

```bash
mosquitto_sub -h test.mosquitto.org -t 'aditya/node01/#' -v
```

**OTA updates:** set `OTA_PASSWORD` in `config.h` and flash once over USB. After that the board
shows up as a network port in the Arduino IDE, or upload with
`pio run -t upload --upload-port node01.local`.

## Milestones

- [x] Task layout, queue, watchdog, Wi-Fi/MQTT publish
- [x] Sensor fault reporting and automatic re-initialisation
- [x] MQTT last will, retained status, reconnect with exponential backoff
- [x] Reset-reason and firmware-version boot report
- [x] OTA firmware updates (password protected)
- [x] Unit tests for payload formatting and backoff (`pio test -e native`)
- [x] CI: builds on Arduino-ESP32 2.0.17 and 3.3.5, runs the unit tests
- [x] Tested on hardware: ESP32 + SHT4x reading and publishing over MQTT
- [ ] Serial log, MQTT output and photos in [`docs/`](docs/)
- [ ] MQTT over TLS with certificate pinning
- [ ] OTA rollback if the new image fails its self-test
- [ ] Deep sleep between samples; measure average current and estimate battery life
- [ ] Offline buffer in NVS or LittleFS when the broker is unreachable
- [ ] Photos, wiring diagram and a short demo video

## License

MIT
