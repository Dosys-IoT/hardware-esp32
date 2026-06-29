#include <Arduino.h>
#include <ArduinoJson.h>
#include <unity.h>

#include "../src/application/ProtocolHelpers.h"
#include "../src/domain/RuntimeConfig.h"

using namespace Dosys;

void test_parse_topic_extracts_device_id_and_event_type() {
    ParsedTopic topic = parseTopic("dosys/devices/1/config/request");
    TEST_ASSERT_TRUE(topic.valid);
    TEST_ASSERT_EQUAL_STRING("1", topic.deviceId.c_str());
    TEST_ASSERT_EQUAL_STRING("config_request", topic.eventType.c_str());
}

void test_parse_topic_extracts_config_response() {
    ParsedTopic topic = parseTopic("dosys/devices/1/config/response");
    TEST_ASSERT_TRUE(topic.valid);
    TEST_ASSERT_EQUAL_STRING("1", topic.deviceId.c_str());
    TEST_ASSERT_EQUAL_STRING("config_response", topic.eventType.c_str());
}

void test_reject_mismatched_device_id() {
    JsonDocument doc;
    doc["deviceId"] = "2";
    TEST_ASSERT_FALSE(payloadDeviceMatches(doc.as<JsonVariantConst>(), "1"));
}

void test_accept_when_device_id_is_missing() {
    JsonDocument doc;
    TEST_ASSERT_TRUE(payloadDeviceMatches(doc.as<JsonVariantConst>(), "1"));
}

void test_runtime_config_roundtrip() {
    JsonDocument doc;
    JsonObject root = doc.to<JsonObject>();
    root["deviceId"] = "1";
    root["configVersion"] = 1;
    root["serverTime"] = "2026-06-27T12:00:00Z";
    root["timezone"] = "America/Lima";

    JsonArray containers = doc["containers"].to<JsonArray>();
    JsonObject container = containers.add<JsonObject>();
    container["containerNumber"] = 1;
    container["medicationName"] = "Demo";
    container["dosageLabel"] = "1 tab";
    container["remainingPills"] = 20;
    container["enabled"] = true;

    JsonArray schedules = doc["schedules"].to<JsonArray>();
    JsonObject schedule = schedules.add<JsonObject>();
    schedule["scheduleId"] = "1";
    schedule["containerNumber"] = 1;
    schedule["time"] = "08:00";
    JsonArray days = schedule["daysOfWeek"].to<JsonArray>();
    days.add("MON");
    days.add("TUE");

    JsonObject thresholds = doc["environmentThresholds"].to<JsonObject>();
    thresholds["temperatureWarning"] = 28;
    thresholds["temperatureCritical"] = 32;
    thresholds["humidityWarning"] = 70;
    thresholds["humidityCritical"] = 80;

    RuntimeConfig cfg;
    TEST_ASSERT_TRUE(parseRuntimeConfig(doc, cfg));
    TEST_ASSERT_EQUAL_UINT8(1, cfg.containerCount);
    TEST_ASSERT_EQUAL_UINT8(1, cfg.scheduleCount);
    TEST_ASSERT_EQUAL_UINT8(28, cfg.thresholds.temperatureWarning);

    JsonDocument out;
    writeRuntimeConfigJson(out, cfg, "req-1");
    TEST_ASSERT_EQUAL_STRING("req-1", out["requestId"]);
}

void setup() {
    delay(100);
    UNITY_BEGIN();
    RUN_TEST(test_parse_topic_extracts_device_id_and_event_type);
    RUN_TEST(test_parse_topic_extracts_config_response);
    RUN_TEST(test_reject_mismatched_device_id);
    RUN_TEST(test_accept_when_device_id_is_missing);
    RUN_TEST(test_runtime_config_roundtrip);
    UNITY_END();
}

void loop() {}
