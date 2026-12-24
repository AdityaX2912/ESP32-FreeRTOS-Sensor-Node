# ESP32 FreeRTOS sensor node

> 🚧 **In progress.** The starting skeleton is here; features are added milestone by milestone below.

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
- **netTask** owns Wi-Fi and MQTT and reconnects on its own; nothing else touches the network.
- **Task watchdog:** every task registers with it, and the board reboots if any task stalls for 15 s.

## Hardware

| Part | Connection |
|---|---|
| ESP32 DevKit (esp32dev) | |
| SHT40 / SHT41 breakout | SDA → GPIO 21, SCL → GPIO 22, 3V3, GND |

## Build and flash

1. Install [PlatformIO](https://platformio.org/) (VS Code extension or CLI).
2. `cp include/config.example.h include/config.h` and fill in your Wi-Fi and MQTT details. `config.h` is git-ignored.
3. `pio run -t upload && pio device monitor`
4. Watch the readings arrive:
   ```bash
   mosquitto_sub -h test.mosquitto.org -t 'aditya/node01/telemetry'
   ```

Written for the PlatformIO `espressif32` platform with Arduino core 2.x. On core 3.x, change
`esp_task_wdt_init` to the `esp_task_wdt_config_t` form.

## Milestones

- [x] Task layout, queue, watchdog, Wi-Fi/MQTT publish
- [ ] Verify on hardware; record serial log and MQTT output in `docs/`
- [ ] MQTT over TLS with certificate pinning
- [ ] OTA firmware updates with rollback if the new image fails its self-test
- [ ] Deep sleep between samples; measure average current and estimate battery life
- [ ] Brownout and reset-reason logging
- [ ] Offline buffer in NVS or SPIFFS when the broker is unreachable
- [ ] Unit tests for payload formatting (`pio test -e native`)
- [ ] Photos, wiring diagram and a short demo video

## License

MIT
