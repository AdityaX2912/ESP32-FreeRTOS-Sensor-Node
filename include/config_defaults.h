// Defaults for anything config.h leaves out, so an older config.h
// keeps building when new settings are added.
#pragma once
#include "config.h"

#ifndef DEVICE_ID
#define DEVICE_ID "node01"
#endif
#ifndef MQTT_TOPIC_BASE
#define MQTT_TOPIC_BASE "aditya/" DEVICE_ID
#endif
#ifndef I2C_SDA_PIN
#define I2C_SDA_PIN 21
#endif
#ifndef I2C_SCL_PIN
#define I2C_SCL_PIN 22
#endif
#ifndef SAMPLE_PERIOD_MS
#define SAMPLE_PERIOD_MS 5000
#endif

#define FW_VERSION "0.3.0"

// Topics: telemetry every sample, status is retained "online"/"offline"
// (the broker publishes "offline" for us if the node drops off).
#define TOPIC_TELEMETRY MQTT_TOPIC_BASE "/telemetry"
#define TOPIC_STATUS    MQTT_TOPIC_BASE "/status"
#define TOPIC_BOOT      MQTT_TOPIC_BASE "/boot"     // retained: firmware version and reset reason
