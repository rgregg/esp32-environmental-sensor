#include <unity.h>
#include "mqtt_tls.h"

static const char* PEM =
  "-----BEGIN CERTIFICATE-----\nMIIB\n-----END CERTIFICATE-----\n";

static Config tlsCfg(const char* host) {
  Config c;
  c.mqttTls = true;
  c.mqttHost = host;
  return c;
}

void test_tls_off_skips_checks() {
  Config c;
  c.mqttHost = "10.1.2.202";          // IP host, no certificate name
  c.mqttCaCert = "garbage";
  TEST_ASSERT_EQUAL_STRING("", validateMqttTls(c).c_str());
}

void test_hostname_host_needs_no_name() {
  Config c = tlsCfg("mqtt.example.com");
  TEST_ASSERT_EQUAL_STRING("", validateMqttTls(c).c_str());
  TEST_ASSERT_EQUAL_STRING("mqtt.example.com", mqttTlsVerifyName(c).c_str());
}

// The certificate can't be checked against a bare IP: Let's Encrypt never
// issues IP certificates, so an IP host must come with the certificate's name.
void test_ip_host_requires_name() {
  Config c = tlsCfg("10.1.2.202");
  std::string err = validateMqttTls(c);
  TEST_ASSERT_TRUE(err.find("certificate name") != std::string::npos);
}

void test_ip_host_with_name_ok() {
  Config c = tlsCfg("10.1.2.202");
  c.mqttTlsServerName = "mqtt.local.example.dev";
  TEST_ASSERT_EQUAL_STRING("", validateMqttTls(c).c_str());
  TEST_ASSERT_EQUAL_STRING("mqtt.local.example.dev", mqttTlsVerifyName(c).c_str());
}

void test_name_overrides_hostname_host() {
  Config c = tlsCfg("broker.lan");
  c.mqttTlsServerName = "mqtt.example.com";
  TEST_ASSERT_EQUAL_STRING("mqtt.example.com", mqttTlsVerifyName(c).c_str());
}

void test_name_with_spaces_rejected() {
  Config c = tlsCfg("10.1.2.202");
  c.mqttTlsServerName = "mqtt example";
  TEST_ASSERT_FALSE(validateMqttTls(c).empty());
}

void test_empty_host_not_checked() {
  Config c = tlsCfg("");
  TEST_ASSERT_EQUAL_STRING("", validateMqttTls(c).c_str());
}

void test_ca_must_be_pem() {
  Config c = tlsCfg("mqtt.example.com");
  c.mqttCaCert = "not a certificate";
  TEST_ASSERT_TRUE(validateMqttTls(c).find("PEM") != std::string::npos);
  c.mqttCaCert = PEM;
  TEST_ASSERT_EQUAL_STRING("", validateMqttTls(c).c_str());
  c.mqttCaCert = "";                   // blank = built-in roots
  TEST_ASSERT_EQUAL_STRING("", validateMqttTls(c).c_str());
}

void test_normalize_pem_strips_cr_and_trims() {
  std::string in = "  \r\n-----BEGIN CERTIFICATE-----\r\nMIIB\r\n-----END CERTIFICATE-----\r\n\r\n";
  TEST_ASSERT_EQUAL_STRING("-----BEGIN CERTIFICATE-----\nMIIB\n-----END CERTIFICATE-----\n",
                           normalizePem(in).c_str());
  TEST_ASSERT_EQUAL_STRING("", normalizePem(" \r\n ").c_str());
}

void test_builtin_roots_present() {
  std::string roots = MQTT_BUILTIN_ROOTS;
  size_t n = 0, p = 0;
  while ((p = roots.find("-----BEGIN CERTIFICATE-----", p)) != std::string::npos) { ++n; ++p; }
  TEST_ASSERT_EQUAL(2, n);   // ISRG Root X1 + X2
}

void setUp() {}
void tearDown() {}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_tls_off_skips_checks);
  RUN_TEST(test_hostname_host_needs_no_name);
  RUN_TEST(test_ip_host_requires_name);
  RUN_TEST(test_ip_host_with_name_ok);
  RUN_TEST(test_name_overrides_hostname_host);
  RUN_TEST(test_name_with_spaces_rejected);
  RUN_TEST(test_empty_host_not_checked);
  RUN_TEST(test_ca_must_be_pem);
  RUN_TEST(test_normalize_pem_strips_cr_and_trims);
  RUN_TEST(test_builtin_roots_present);
  return UNITY_END();
}
