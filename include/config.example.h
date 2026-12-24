// Copy this file to config.h and fill in your own values.
// config.h is in .gitignore, so your passwords never reach GitHub.
#pragma once

#define WIFI_SSID      "your-wifi-name"
#define WIFI_PASSWORD  "your-wifi-password"

#define MQTT_HOST      "test.mosquitto.org"   // or your own broker
#define MQTT_PORT      1883
#define MQTT_CLIENT_ID "esp32-node-01"
#define MQTT_TOPIC     "aditya/node01/telemetry"

#define I2C_SDA_PIN    21
#define I2C_SCL_PIN    22

#define SAMPLE_PERIOD_MS 5000
