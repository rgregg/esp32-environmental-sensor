#include "mqtt_publisher.h"
#include "mqtt_format.h"
#include "mqtt_tls.h"
#include "static_ip.h"
#include <Arduino.h>

void MqttPublisher::configure(const Config& cfg) {
  // PubSubClient only reads the host on the next connect(), so without this a
  // host/port/credential change (or disabling MQTT) would keep publishing to
  // the old broker until that socket happened to drop.
  if (mqttConnectionSettingsChanged(cfg_, cfg) && client_.connected()) client_.disconnect();
  cfg_ = cfg;
  lastError_.clear();
  uint32_t ip = 0;
  bool hostIsIp = parseIpv4(cfg_.mqttHost, ip);
  if (cfg_.mqttTls) {
    // cfg_ owns the PEM string, so the pointer stays valid until the next configure().
    tls_.setTrust(mqttTlsVerifyName(cfg_),
                  cfg_.mqttCaCert.empty() ? MQTT_BUILTIN_ROOTS : cfg_.mqttCaCert.c_str());
    tls_.setHandshakeTimeout(10);
    client_.setClient(tls_);
  } else {
    client_.setClient(net_);
  }
  // With TLS and an IP host, connect by IPAddress so MqttTlsClient can verify
  // the certificate against the configured name instead of the IP string.
  if (cfg_.mqttTls && hostIsIp) {
    client_.setServer(IPAddress((ip >> 24) & 0xff, (ip >> 16) & 0xff, (ip >> 8) & 0xff, ip & 0xff),
                      cfg_.mqttPort);
  } else {
    client_.setServer(cfg_.mqttHost.c_str(), cfg_.mqttPort);
  }
  client_.setSocketTimeout(4);
  client_.setBufferSize(512);   // discovery payloads exceed the 256 default
  discoverySent_ = false;
}

bool MqttPublisher::reconnect() {
  if (cfg_.mqttHost.empty()) return false;
  std::string clientId = cfg_.deviceName.empty() ? "esp32-env" : cfg_.deviceName;
  bool ok = cfg_.mqttUser.empty()
    ? client_.connect(clientId.c_str())
    : client_.connect(clientId.c_str(), cfg_.mqttUser.c_str(), cfg_.mqttPassword.c_str());
  if (ok) {
    discoverySent_ = false;  // resend discovery after each (re)connect
    lastError_.clear();
    return true;
  }
  char buf[120] = "";
  int state = client_.state();
  if (cfg_.mqttTls) tls_.lastError(buf, sizeof(buf));
  // PubSubClient state 4/5 = bad credentials / not authorised (broker reached).
  lastError_ = "state " + std::to_string(state) + (buf[0] ? std::string(", TLS: ") + buf : "");
  Serial.printf("mqtt connect failed: %s\n", lastError_.c_str());
  return false;
}

void MqttPublisher::refreshStatus() {
  std::string t;
  std::string mode = cfg_.mqttTls ? "TLS" : "plain";
  if (!cfg_.mqttEnabled) t = "disabled";
  else if (cfg_.mqttHost.empty()) t = "no host set";
  else if (client_.connected()) t = "connected (" + mode + ")";
  else t = "not connected (" + mode + ")" + (lastError_.empty() ? "" : ": " + lastError_);
  snprintf(status_, sizeof(status_), "%s", t.c_str());
}

void MqttPublisher::loop() {
  static uint32_t lastStatus = 0;
  if (millis() - lastStatus > 1000) { lastStatus = millis(); refreshStatus(); }
  if (!cfg_.mqttEnabled) return;
  if (!client_.connected()) {
    static uint32_t lastTry = 0;
    if (millis() - lastTry > 5000) { lastTry = millis(); reconnect(); }
  }
  client_.loop();
}

void MqttPublisher::publishDiscovery(const std::string& device, const ReadingSet& readings) {
  for (const auto& r : readings) {
    std::string topic = discoveryTopic(cfg_.mqttDiscoveryPrefix, device, r.name);
    std::string st = stateTopic(cfg_.mqttBaseTopic, device, r.name);
    std::string payload = discoveryPayload(device, r, st);
    client_.publish(topic.c_str(), payload.c_str(), true);  // retained
  }
  discoverySent_ = true;
}

void MqttPublisher::publish(const std::string& device, const ReadingSet& readings) {
  if (!cfg_.mqttEnabled || !client_.connected()) return;
  if (cfg_.mqttDiscovery && !discoverySent_ && !readings.empty()) publishDiscovery(device, readings);
  for (const auto& r : readings) {
    std::string topic = stateTopic(cfg_.mqttBaseTopic, device, r.name);
    char val[32];
    snprintf(val, sizeof(val), "%.2f", r.value);
    client_.publish(topic.c_str(), val);
  }
}
