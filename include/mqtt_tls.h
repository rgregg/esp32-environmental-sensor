#pragma once
#include <string>
#include "config.h"

// Framework-agnostic MQTT-over-TLS settings handling, unit-tested on the host.

// Trust anchors used when no CA certificate is configured: ISRG Root X1 (RSA)
// and ISRG Root X2 (ECDSA), the Let's Encrypt roots.
extern const char MQTT_BUILTIN_ROOTS[];

// The name the broker's certificate must carry: the configured certificate
// name if set, otherwise the host itself.
std::string mqttTlsVerifyName(const Config& c);

// PEM text as pasted into a form: CRLF -> LF, surrounding whitespace trimmed,
// one trailing newline kept. Blank input -> "".
std::string normalizePem(const std::string& pem);

// "" when the TLS settings are usable, otherwise a short reason. Checks
// nothing when TLS is off.
std::string validateMqttTls(const Config& c);
