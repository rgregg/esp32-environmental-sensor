#pragma once
#include <string>
#include "config.h"

// Brings up Ethernet. With cfg.useStaticIp and valid settings the static
// address is applied before the link comes up, so no DHCP request is ever
// sent. Invalid static settings fall back to DHCP (and are reported).
bool netBegin(const std::string& hostname, const Config& cfg);
std::string netIp();
bool netConnected();
// "dhcp", "static", or "dhcp (static settings invalid: <reason>)".
std::string netMode();
