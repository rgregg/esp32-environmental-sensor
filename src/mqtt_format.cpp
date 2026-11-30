#include "mqtt_format.h"
#include <ArduinoJson.h>

std::string stateTopic(const std::string& base, const std::string& device,
                       const std::string& reading) {
  return base + "/" + device + "/" + reading;
}

std::string discoveryTopic(const std::string& prefix, const std::string& device,
                           const std::string& reading) {
  return prefix + "/sensor/" + device + "_" + reading + "/config";
}

static const char* deviceClassFor(const std::string& name) {
  if (name == "temperature") return "temperature";
  if (name == "humidity") return "humidity";
  if (name == "pressure") return "pressure";
  if (name == "eco2") return "carbon_dioxide";
  if (name == "tvoc") return "volatile_organic_compounds_parts";   // ppb, not ug/m3
  return nullptr;
}

std::string discoveryPayload(const std::string& device, const Reading& r,
                             const std::string& stateTopicStr) {
  JsonDocument d;
  d["name"] = device + " " + r.name;
  d["unique_id"] = device + "_" + r.name;
  d["state_topic"] = stateTopicStr;
  d["unit_of_measurement"] = r.unit;
  const char* dc = deviceClassFor(r.name);
  if (dc) d["device_class"] = dc;
  d["state_class"] = "measurement";
  std::string out;
  serializeJson(d, out);
  return out;
}

bool mqttConnectionSettingsChanged(const Config& before, const Config& after) {
  return before.mqttEnabled != after.mqttEnabled ||
         before.mqttHost != after.mqttHost ||
         before.mqttPort != after.mqttPort ||
         before.mqttUser != after.mqttUser ||
         before.mqttPassword != after.mqttPassword ||
         before.mqttTls != after.mqttTls ||
         before.mqttTlsServerName != after.mqttTlsServerName ||
         before.mqttCaCert != after.mqttCaCert;
}
