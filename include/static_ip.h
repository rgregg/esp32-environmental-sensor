#pragma once
#include <string>
#include <cstdint>

// Framework-agnostic static IPv4 handling, unit-tested on the host.
// Addresses are host-order: "a.b.c.d" -> (a<<24)|(b<<16)|(c<<8)|d.

// Strict dotted-quad parse: four decimal octets 0-255, no leading zeros or signs.
// Surrounding whitespace is ignored.
bool parseIpv4(const std::string& s, uint32_t& out);

struct StaticIp {
  uint32_t ip = 0, gateway = 0, subnet = 0, dns = 0;  // dns 0 = none
};

// Returns "" and fills `out` when the settings are usable, otherwise a short
// human-readable reason. IP, gateway and subnet are required; DNS is optional.
std::string validateStaticIp(const std::string& ip, const std::string& gateway,
                             const std::string& subnet, const std::string& dns,
                             StaticIp& out);
