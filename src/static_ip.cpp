#include "static_ip.h"

static std::string trim(const std::string& s) {
  size_t b = s.find_first_not_of(" \t\r\n");
  if (b == std::string::npos) return "";
  size_t e = s.find_last_not_of(" \t\r\n");
  return s.substr(b, e - b + 1);
}

bool parseIpv4(const std::string& raw, uint32_t& out) {
  std::string s = trim(raw);
  uint32_t addr = 0;
  int octets = 0;
  size_t i = 0;
  while (true) {
    size_t start = i;
    uint32_t val = 0;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
      val = val * 10 + (s[i] - '0');
      if (val > 255) return false;
      ++i;
    }
    size_t len = i - start;
    if (len == 0 || len > 3) return false;
    if (len > 1 && s[start] == '0') return false;  // no leading zeros (octal ambiguity)
    addr = (addr << 8) | val;
    ++octets;
    if (i == s.size()) break;
    if (s[i] != '.' || octets == 4) return false;
    ++i;
  }
  if (octets != 4) return false;
  out = addr;
  return true;
}

static bool contiguousMask(uint32_t m) {
  // A valid mask is ones followed by zeros: ~m + 1 is a power of two.
  uint32_t inv = ~m;
  return (inv & (inv + 1)) == 0;
}

static int prefixLen(uint32_t m) {
  int n = 0;
  while (m & 0x80000000u) { ++n; m <<= 1; }
  return n;
}

// A unicast host address usable on `mask`'s subnet.
static const char* hostProblem(uint32_t a, uint32_t mask) {
  uint8_t first = a >> 24;
  if (first == 0) return "is in 0.0.0.0/8";
  if (first == 127) return "is a loopback address";
  if (first >= 224) return "is multicast/reserved";
  if ((a & ~mask) == 0) return "is the subnet's network address";
  if ((a & ~mask) == ~mask) return "is the subnet's broadcast address";
  return nullptr;
}

std::string validateStaticIp(const std::string& ipS, const std::string& gwS,
                             const std::string& snS, const std::string& dnsS,
                             StaticIp& out) {
  StaticIp r;
  if (!parseIpv4(ipS, r.ip)) return "IP address is missing or not a valid IPv4 address";
  if (!parseIpv4(snS, r.subnet)) return "subnet mask is missing or not a valid IPv4 address";
  if (!contiguousMask(r.subnet)) return "subnet mask is not contiguous (e.g. 255.255.255.0)";
  int pl = prefixLen(r.subnet);
  if (pl < 8 || pl > 30) return "subnet mask must be between /8 and /30";
  if (!parseIpv4(gwS, r.gateway)) return "gateway is missing or not a valid IPv4 address";
  if (const char* p = hostProblem(r.ip, r.subnet)) return std::string("IP address ") + p;
  if (const char* p = hostProblem(r.gateway, r.subnet)) return std::string("gateway ") + p;
  if ((r.ip & r.subnet) != (r.gateway & r.subnet)) return "gateway is not on the IP address's subnet";
  if (r.ip == r.gateway) return "gateway must differ from the IP address";
  if (!trim(dnsS).empty()) {
    if (!parseIpv4(dnsS, r.dns) || r.dns == 0) return "DNS server is not a valid IPv4 address";
  }
  out = r;
  return "";
}
