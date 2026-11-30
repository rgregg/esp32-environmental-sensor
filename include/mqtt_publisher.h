#pragma once
#include "publisher.h"
#include <NetworkClient.h>
#include <NetworkClientSecure.h>
#include <PubSubClient.h>

// TLS client that verifies the broker certificate against a chosen name even
// when PubSubClient connects by IP address. The stock connect(ip, port) would
// check the certificate against the IP string, which never matches.
class MqttTlsClient : public NetworkClientSecure {
public:
  using NetworkClientSecure::connect;
  void setTrust(const std::string& verifyName, const char* caPem) {
    name_ = verifyName;
    ca_ = caPem;
    setCACert(caPem);
  }
  int connect(IPAddress ip, uint16_t port) override {
    return NetworkClientSecure::connect(ip, port, name_.empty() ? nullptr : name_.c_str(),
                                        ca_, nullptr, nullptr);
  }

private:
  std::string name_;
  const char* ca_ = nullptr;
};

class MqttPublisher : public Publisher {
public:
  MqttPublisher() : client_(net_) {}
  void configure(const Config& cfg) override;
  void loop() override;
  void publish(const std::string& device, const ReadingSet& readings) override;
  bool connected() const override { return client_.connected(); }
  // One line for the status page, e.g. "connected (TLS)" or the last error.
  // Safe to call from the web server task: it only copies a buffer that
  // loop() refreshes, and never touches the (non-thread-safe) TLS client.
  std::string statusText() const { return std::string(status_); }

private:
  bool reconnect();
  void publishDiscovery(const std::string& device, const ReadingSet& readings);
  NetworkClient net_;
  MqttTlsClient tls_;
  // mutable: PubSubClient::connected() is not const in this library version,
  // but connected() is logically a const query on Publisher's interface.
  mutable PubSubClient client_;
  Config cfg_;
  bool discoverySent_ = false;
  void refreshStatus();
  std::string lastError_;
  char status_[200] = "starting";
};
