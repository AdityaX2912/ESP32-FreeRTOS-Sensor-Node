#include <string.h>
#include <math.h>
#include <unity.h>
#include "telemetry.h"

void setUp() {}
void tearDown() {}

static TelemetrySample sample() {
  TelemetrySample s{};
  s.tempC = 23.456f; s.humidity = 41.27f; s.sensorOk = true;
  s.seq = 7; s.uptimeMs = 120000; s.rssi = -61; s.freeHeap = 214000;
  return s;
}

static void test_valid_reading() {
  TEST_ASSERT_TRUE(telemetry_reading_valid(23.5f, 40.0f));
  TEST_ASSERT_TRUE(telemetry_reading_valid(-40.0f, 0.0f));
  TEST_ASSERT_TRUE(telemetry_reading_valid(125.0f, 100.0f));
}

static void test_invalid_reading() {
  TEST_ASSERT_FALSE(telemetry_reading_valid(NAN, 40.0f));
  TEST_ASSERT_FALSE(telemetry_reading_valid(23.0f, NAN));
  TEST_ASSERT_FALSE(telemetry_reading_valid(-41.0f, 40.0f));
  TEST_ASSERT_FALSE(telemetry_reading_valid(23.0f, 100.5f));
}

static void test_json_ok() {
  char buf[160];
  TelemetrySample s = sample();
  int n = telemetry_format_json(s, "node01", buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING(
      "{\"id\":\"node01\",\"seq\":7,\"t\":23.46,\"rh\":41.3,"
      "\"up\":120000,\"rssi\":-61,\"heap\":214000}", buf);
  TEST_ASSERT_EQUAL_INT((int)strlen(buf), n);
}

static void test_json_sensor_fault_uses_null() {
  char buf[160];
  TelemetrySample s = sample();
  s.sensorOk = false; s.tempC = NAN;
  TEST_ASSERT_GREATER_THAN(0, telemetry_format_json(s, "node01", buf, sizeof buf));
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"t\":null"));
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"err\":\"sensor\""));
  TEST_ASSERT_NULL(strstr(buf, "nan"));
}

static void test_json_too_small_buffer() {
  char buf[20];
  TelemetrySample s = sample();
  TEST_ASSERT_EQUAL_INT(-1, telemetry_format_json(s, "node01", buf, sizeof buf));
  TEST_ASSERT_EQUAL_STRING("", buf);
}

static void test_backoff() {
  TEST_ASSERT_EQUAL_UINT32(1000, backoff_next_ms(0, 1000, 60000));
  TEST_ASSERT_EQUAL_UINT32(2000, backoff_next_ms(1000, 1000, 60000));
  TEST_ASSERT_EQUAL_UINT32(60000, backoff_next_ms(32000, 1000, 60000));
  TEST_ASSERT_EQUAL_UINT32(60000, backoff_next_ms(60000, 1000, 60000));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_valid_reading);
  RUN_TEST(test_invalid_reading);
  RUN_TEST(test_json_ok);
  RUN_TEST(test_json_sensor_fault_uses_null);
  RUN_TEST(test_json_too_small_buffer);
  RUN_TEST(test_backoff);
  return UNITY_END();
}
