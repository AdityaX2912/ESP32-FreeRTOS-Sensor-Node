// Copy this file to config.h and fill in your own values.
// config.h is in .gitignore, so your passwords never reach GitHub.
#pragma once

#define WIFI_SSID      "your-wifi-name"
#define WIFI_PASSWORD  "your-wifi-password"

#define DEVICE_ID      "node01"               // used in topics and as the MQTT client id
#define MQTT_HOST      "test.mosquitto.org"   // or your own broker
#define MQTT_PORT      1883
// #define MQTT_USER   "user"                 // leave commented out for an open broker
// #define MQTT_PASS   "password"

// Over-the-air updates: set a password to enable them (left out = OTA off).
// #define OTA_PASSWORD "choose-a-long-password"

// Optional settings (defaults are in config_defaults.h):
// #define MQTT_TOPIC_BASE  "aditya/" DEVICE_ID
// #define I2C_SDA_PIN      21
// #define I2C_SCL_PIN      22
// #define SAMPLE_PERIOD_MS 5000
