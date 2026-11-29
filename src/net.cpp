#include "net.h"
#include "static_ip.h"
#include <Arduino.h>
#include <ETH.h>
#include <ESPmDNS.h>

static volatile bool s_gotIp = false;
static bool s_static = false;
static std::string s_mode = "dhcp";

static void onEthEvent(arduino_event_id_t event) {
  if (event == ARDUINO_EVENT_ETH_GOT_IP) s_gotIp = true;
  // With a static address there is no lease to wait for: link up == usable.
  if (event == ARDUINO_EVENT_ETH_CONNECTED && s_static) s_gotIp = true;
  if (event == ARDUINO_EVENT_ETH_DISCONNECTED) s_gotIp = false;
}

static IPAddress toIp(uint32_t a) {
  return IPAddress((a >> 24) & 0xff, (a >> 16) & 0xff, (a >> 8) & 0xff, a & 0xff);
}

bool netBegin(const std::string& hostname, const Config& cfg) {
  Network.onEvent(onEthEvent);
  ETH.begin();               // uses board pin defaults for esp32-poe-iso
  ETH.setHostname(hostname.c_str());
  if (cfg.useStaticIp) {
    StaticIp sip;
    std::string err = validateStaticIp(cfg.ip, cfg.gateway, cfg.subnet, cfg.dns, sip);
    // config() stops the DHCP client; called right after begin(), before the
    // PHY has negotiated a link, so no DHCP DISCOVER goes out.
    if (err.empty() &&
        ETH.config(toIp(sip.ip), toIp(sip.gateway), toIp(sip.subnet), toIp(sip.dns))) {
      s_static = true;
      s_mode = "static";
    } else {
      s_mode = "dhcp (static settings invalid: " + (err.empty() ? std::string("ETH.config failed") : err) + ")";
      Serial.printf("Static IP not applied: %s; using DHCP\n", s_mode.c_str());
    }
  }
  uint32_t start = millis();
  while (!s_gotIp && millis() - start < 15000) delay(100);
  if (!s_gotIp) return false;
  if (MDNS.begin(hostname.c_str())) {
    MDNS.addService("http", "tcp", 80);
  }
  return true;
}

std::string netIp() {
  if (!s_gotIp) return "0.0.0.0";
  return std::string(ETH.localIP().toString().c_str());
}

bool netConnected() { return s_gotIp; }

std::string netMode() { return s_mode; }
