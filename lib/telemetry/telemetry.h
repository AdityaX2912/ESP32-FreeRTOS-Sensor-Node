// Pure C++ helpers with no Arduino dependency, so they can be unit-tested
// on a PC with `pio test -e native`.
#pragma once
#include <stddef.h>
#include <stdint.h>

struct TelemetrySample {
  float    tempC;
  float    humidity;
  bool     sensorOk;
  uint32_t seq;        // increments on every sample, shows dropped messages
  uint32_t uptimeMs;
  int32_t  rssi;       // Wi-Fi signal strength in dBm
  uint32_t freeHeap;
};

// True when a reading is a real number inside the SHT4x's rated range.
bool telemetry_reading_valid(float tempC, float humidity);

// Writes the sample as one line of JSON. A failed reading is sent as null,
// because NaN is not valid JSON. Returns the length written, or -1 if
// `out` is too small (nothing partial is ever published).
int telemetry_format_json(const TelemetrySample &s, const char *deviceId,
                          char *out, size_t outLen);

// Exponential backoff for reconnects: doubles the delay up to maxMs.
uint32_t backoff_next_ms(uint32_t currentMs, uint32_t minMs, uint32_t maxMs);
