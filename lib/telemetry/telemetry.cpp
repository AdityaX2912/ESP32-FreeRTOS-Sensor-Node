#include "telemetry.h"
#include <math.h>
#include <stdio.h>

bool telemetry_reading_valid(float tempC, float humidity) {
  if (isnan(tempC) || isnan(humidity)) return false;
  if (tempC < -40.0f || tempC > 125.0f) return false;
  if (humidity < 0.0f || humidity > 100.0f) return false;
  return true;
}

int telemetry_format_json(const TelemetrySample &s, const char *deviceId,
                          char *out, size_t outLen) {
  if (out == nullptr || outLen == 0) return -1;
  int n;
  if (s.sensorOk) {
    n = snprintf(out, outLen,
                 "{\"id\":\"%s\",\"seq\":%lu,\"t\":%.2f,\"rh\":%.1f,"
                 "\"up\":%lu,\"rssi\":%ld,\"heap\":%lu}",
                 deviceId, (unsigned long)s.seq, (double)s.tempC,
                 (double)s.humidity, (unsigned long)s.uptimeMs,
                 (long)s.rssi, (unsigned long)s.freeHeap);
  } else {
    n = snprintf(out, outLen,
                 "{\"id\":\"%s\",\"seq\":%lu,\"t\":null,\"rh\":null,"
                 "\"up\":%lu,\"rssi\":%ld,\"heap\":%lu,\"err\":\"sensor\"}",
                 deviceId, (unsigned long)s.seq, (unsigned long)s.uptimeMs,
                 (long)s.rssi, (unsigned long)s.freeHeap);
  }
  if (n < 0 || (size_t)n >= outLen) {
    out[0] = '\0';
    return -1;
  }
  return n;
}

uint32_t backoff_next_ms(uint32_t currentMs, uint32_t minMs, uint32_t maxMs) {
  if (currentMs < minMs) return minMs;
  if (currentMs >= maxMs / 2) return maxMs;
  return currentMs * 2;
}
