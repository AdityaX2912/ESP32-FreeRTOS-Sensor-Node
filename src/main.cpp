// ESP32 FreeRTOS sensor node.
// Three tasks share data through a queue:
//   sensorTask  reads the SHT4x over I2C every SAMPLE_PERIOD_MS
//   netTask     owns Wi-Fi and MQTT, reconnects with backoff, publishes
//   healthTask  reports heap and stack headroom
// Every task is registered with the task watchdog.

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <Adafruit_SHT4x.h>
#include <esp_task_wdt.h>
#include <esp_system.h>
#include <ArduinoOTA.h>
#include "config_defaults.h"
#include "telemetry.h"

static constexpr uint32_t WDT_TIMEOUT_S      = 15;
static constexpr uint32_t BACKOFF_MIN_MS     = 1000;
static constexpr uint32_t BACKOFF_MAX_MS     = 60000;
static constexpr uint32_t SENSOR_RETRY_EVERY = 10;   // samples between re-init attempts

static QueueHandle_t readingQueue;
static Adafruit_SHT4x sht4;
static WiFiClient wifiClient;
static PubSubClient mqtt(wifiClient);
static TaskHandle_t sensorHandle, netHandle, healthHandle;

// ---- watchdog: Arduino core 2.x and 3.x use different init calls ----
static void watchdogInit() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  esp_task_wdt_config_t cfg = {
      .timeout_ms = WDT_TIMEOUT_S * 1000,
      .idle_core_mask = 0,
      .trigger_panic = true,
  };
  esp_task_wdt_reconfigure(&cfg);
#else
  esp_task_wdt_init(WDT_TIMEOUT_S, true);
#endif
}

// ---- sensor ----
static bool sensorBegin() {
  if (!sht4.begin(&Wire)) return false;
  sht4.setPrecision(SHT4X_HIGH_PRECISION);
  sht4.setHeater(SHT4X_NO_HEATER);
  return true;
}

static void queueNewest(const TelemetrySample &s) {
  // Keep only the newest samples if the network task falls behind.
  if (xQueueSend(readingQueue, &s, 0) != pdTRUE) {
    TelemetrySample dropped;
    xQueueReceive(readingQueue, &dropped, 0);
    xQueueSend(readingQueue, &s, 0);
  }
}

static void sensorTask(void *) {
  esp_task_wdt_add(nullptr);
  bool ready = sensorBegin();
  if (!ready) log_e("SHT4x not found: check wiring and I2C address 0x44");
  uint32_t seq = 0, sinceRetry = 0;
  TickType_t lastWake = xTaskGetTickCount();

  for (;;) {
    TelemetrySample s{};
    s.seq = ++seq;
    s.sensorOk = false;

    if (!ready && ++sinceRetry >= SENSOR_RETRY_EVERY) {
      sinceRetry = 0;
      ready = sensorBegin();
      if (ready) log_i("SHT4x recovered");
    }
    if (ready) {
      sensors_event_t hum, temp;
      if (sht4.getEvent(&hum, &temp) &&
          telemetry_reading_valid(temp.temperature, hum.relative_humidity)) {
        s.tempC = temp.temperature;
        s.humidity = hum.relative_humidity;
        s.sensorOk = true;
      } else {
        log_w("SHT4x read failed or out of range");
        ready = false;      // try a fresh begin() on a later sample
      }
    }
    s.uptimeMs = millis();
    queueNewest(s);   // faults are published too, so the broker sees them

    esp_task_wdt_reset();
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
  }
}

// ---- boot report ----
static const char *resetReasonName(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON:  return "power_on";
    case ESP_RST_EXT:      return "external_pin";
    case ESP_RST_SW:       return "software";
    case ESP_RST_PANIC:    return "panic";
    case ESP_RST_INT_WDT:  return "interrupt_watchdog";
    case ESP_RST_TASK_WDT: return "task_watchdog";
    case ESP_RST_WDT:      return "other_watchdog";
    case ESP_RST_DEEPSLEEP:return "deep_sleep";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_SDIO:     return "sdio";
    default:               return "unknown";
  }
}

// Published once per boot (retained), so a crash loop or brownout shows up
// on the broker even when nobody is watching the serial port.
static void publishBootReport() {
  char msg[160];
  snprintf(msg, sizeof msg,
           "{\"id\":\"%s\",\"fw\":\"%s\",\"reset\":\"%s\",\"heap\":%lu}",
           DEVICE_ID, FW_VERSION, resetReasonName(esp_reset_reason()),
           (unsigned long)ESP.getFreeHeap());
  mqtt.publish(TOPIC_BOOT, msg, true);
}

// ---- OTA ----
// Enabled only when OTA_PASSWORD is set in config.h.
static void otaBegin() {
#ifdef OTA_PASSWORD
  ArduinoOTA.setHostname(DEVICE_ID);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([] { log_i("OTA update starting"); });
  // The upload runs inside ArduinoOTA.handle() on netTask, so keep the
  // watchdog fed while chunks arrive.
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
    esp_task_wdt_reset();
    static unsigned int lastPct = 101;
    unsigned int pct = total ? done * 100 / total : 0;
    if (pct / 10 != lastPct / 10) log_i("OTA %u%%", pct);
    lastPct = pct;
  });
  ArduinoOTA.onEnd([] { log_i("OTA done, rebooting"); });
  ArduinoOTA.onError([](ota_error_t e) { log_e("OTA error %u", e); });
  ArduinoOTA.begin();
  log_i("OTA ready: hostname %s", DEVICE_ID);
#endif
}

static void otaHandle() {
#ifdef OTA_PASSWORD
  ArduinoOTA.handle();
#endif
}

// ---- network ----
static bool mqttConnect() {
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  // Last will: if the node vanishes, the broker publishes "offline" for it.
#if defined(MQTT_USER) && defined(MQTT_PASS)
  bool ok = mqtt.connect(DEVICE_ID, MQTT_USER, MQTT_PASS,
                         TOPIC_STATUS, 1, true, "offline");
#else
  bool ok = mqtt.connect(DEVICE_ID, TOPIC_STATUS, 1, true, "offline");
#endif
  if (!ok) {
    log_w("MQTT connect failed, state %d", mqtt.state());
    return false;
  }
  mqtt.publish(TOPIC_STATUS, "online", true);
  static bool bootReported = false;
  if (!bootReported) { publishBootReport(); bootReported = true; }
  log_i("MQTT connected to %s", MQTT_HOST);
  return true;
}

static void netTask(void *) {
  esp_task_wdt_add(nullptr);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);     // the Wi-Fi driver handles re-association
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  bool wifiWasUp = false, otaStarted = false;
  uint32_t backoffMs = 0, nextAttemptMs = 0;

  for (;;) {
    esp_task_wdt_reset();
    const bool wifiUp = WiFi.status() == WL_CONNECTED;
    if (wifiUp != wifiWasUp) {
      wifiWasUp = wifiUp;
      if (wifiUp) {
        log_i("Wi-Fi up, IP %s, RSSI %d dBm",
              WiFi.localIP().toString().c_str(), WiFi.RSSI());
        if (!otaStarted) { otaBegin(); otaStarted = true; }
      } else {
        log_w("Wi-Fi lost, waiting for the driver to reconnect");
      }
    }

    // Reconnect MQTT without blocking: one attempt, then wait out the backoff.
    if (wifiUp && !mqtt.connected() && (int32_t)(millis() - nextAttemptMs) >= 0) {
      if (mqttConnect()) {
        backoffMs = 0;
      } else {
        backoffMs = backoff_next_ms(backoffMs, BACKOFF_MIN_MS, BACKOFF_MAX_MS);
        nextAttemptMs = millis() + backoffMs;
        log_i("next MQTT attempt in %lu ms", (unsigned long)backoffMs);
      }
    }

    TelemetrySample s;
    if (xQueueReceive(readingQueue, &s, pdMS_TO_TICKS(250)) == pdTRUE) {
      if (mqtt.connected()) {
        s.rssi = WiFi.RSSI();
        s.freeHeap = ESP.getFreeHeap();
        char payload[192];
        if (telemetry_format_json(s, DEVICE_ID, payload, sizeof payload) > 0) {
          if (!mqtt.publish(TOPIC_TELEMETRY, payload)) log_w("publish failed");
        }
      } else {
        queueNewest(s);   // put it back; newest-wins keeps the queue fresh
        vTaskDelay(pdMS_TO_TICKS(250));
      }
    }
    mqtt.loop();
    if (wifiUp) otaHandle();
  }
}

// ---- health ----
static void healthTask(void *) {
  esp_task_wdt_add(nullptr);
  for (;;) {
    log_i("heap free %lu B (min %lu) | stack left: sensor %u, net %u, health %u",
          (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMinFreeHeap(),
          (unsigned)uxTaskGetStackHighWaterMark(sensorHandle),
          (unsigned)uxTaskGetStackHighWaterMark(netHandle),
          (unsigned)uxTaskGetStackHighWaterMark(nullptr));
    esp_task_wdt_reset();
    vTaskDelay(pdMS_TO_TICKS(10000));
  }
}

void setup() {
  Serial.begin(115200);
  log_i("ESP32 sensor node %s, firmware %s", DEVICE_ID, FW_VERSION);
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);

  readingQueue = xQueueCreate(4, sizeof(TelemetrySample));
  watchdogInit();   // reboot if any task stalls for WDT_TIMEOUT_S

  xTaskCreatePinnedToCore(sensorTask, "sensor", 3072, nullptr, 2, &sensorHandle, 1);
  xTaskCreatePinnedToCore(netTask,    "net",    6144, nullptr, 1, &netHandle,    0);
  xTaskCreatePinnedToCore(healthTask, "health", 2048, nullptr, 1, &healthHandle, 1);
}

void loop() {
  vTaskDelete(nullptr);   // all work happens in the tasks above
}
