// ESP32 FreeRTOS sensor node: starting skeleton.
// Three tasks share data through a queue:
//   sensorTask  reads the SHT4x over I2C every SAMPLE_PERIOD_MS
//   netTask     keeps Wi-Fi and MQTT connected and publishes readings
//   healthTask  feeds the task watchdog and reports heap and stack headroom
// Milestones for growing this into the full project are in README.md.

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <Adafruit_SHT4x.h>
#include <esp_task_wdt.h>
#include "config.h"

struct Reading {
  float tempC;
  float humidity;
  uint32_t takenAtMs;
};

static QueueHandle_t readingQueue;
static Adafruit_SHT4x sht4;
static WiFiClient wifiClient;
static PubSubClient mqtt(wifiClient);

static TaskHandle_t sensorHandle, netHandle, healthHandle;

static void sensorTask(void *) {
  esp_task_wdt_add(nullptr);
  TickType_t lastWake = xTaskGetTickCount();
  for (;;) {
    sensors_event_t hum, temp;
    if (sht4.getEvent(&hum, &temp)) {
      Reading r{temp.temperature, hum.relative_humidity, millis()};
      // Keep only the newest reading if the network task falls behind.
      if (xQueueSend(readingQueue, &r, 0) != pdTRUE) {
        Reading dropped;
        xQueueReceive(readingQueue, &dropped, 0);
        xQueueSend(readingQueue, &r, 0);
      }
    } else {
      log_w("SHT4x read failed");
    }
    esp_task_wdt_reset();
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
  }
}

static bool ensureConnected() {
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    for (int i = 0; i < 20 && WiFi.status() != WL_CONNECTED; i++) {
      esp_task_wdt_reset();
      vTaskDelay(pdMS_TO_TICKS(500));
    }
    if (WiFi.status() != WL_CONNECTED) return false;
    log_i("Wi-Fi up, IP %s", WiFi.localIP().toString().c_str());
  }
  if (!mqtt.connected()) {
    mqtt.setServer(MQTT_HOST, MQTT_PORT);
    if (!mqtt.connect(MQTT_CLIENT_ID)) {
      log_w("MQTT connect failed, state %d", mqtt.state());
      return false;
    }
    log_i("MQTT connected");
  }
  return true;
}

static void netTask(void *) {
  esp_task_wdt_add(nullptr);
  for (;;) {
    esp_task_wdt_reset();
    Reading r;
    if (xQueueReceive(readingQueue, &r, pdMS_TO_TICKS(1000)) == pdTRUE) {
      if (ensureConnected()) {
        char payload[96];
        snprintf(payload, sizeof payload,
                 "{\"t\":%.2f,\"rh\":%.1f,\"ms\":%lu}",
                 r.tempC, r.humidity, (unsigned long)r.takenAtMs);
        if (!mqtt.publish(MQTT_TOPIC, payload)) log_w("publish failed");
      }
    }
    mqtt.loop();
  }
}

static void healthTask(void *) {
  esp_task_wdt_add(nullptr);
  for (;;) {
    log_i("heap free %u B | stack left: sensor %u, net %u words",
          ESP.getFreeHeap(),
          uxTaskGetStackHighWaterMark(sensorHandle),
          uxTaskGetStackHighWaterMark(netHandle));
    esp_task_wdt_reset();
    vTaskDelay(pdMS_TO_TICKS(10000));
  }
}

void setup() {
  Serial.begin(115200);
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  if (!sht4.begin()) {
    log_e("SHT4x not found: check wiring and I2C address 0x44");
  }
  sht4.setPrecision(SHT4X_HIGH_PRECISION);

  readingQueue = xQueueCreate(4, sizeof(Reading));
  esp_task_wdt_init(15, true);   // reboot if any task stalls for 15 s

  xTaskCreatePinnedToCore(sensorTask, "sensor", 3072, nullptr, 2, &sensorHandle, 1);
  xTaskCreatePinnedToCore(netTask,    "net",    6144, nullptr, 1, &netHandle,    0);
  xTaskCreatePinnedToCore(healthTask, "health", 3072, nullptr, 1, &healthHandle, 1);
}

void loop() {
  vTaskDelete(nullptr);   // all work happens in the tasks above
}
