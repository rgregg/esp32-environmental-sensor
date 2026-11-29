#include <unity.h>
#include "static_ip.h"

static std::string v(const char* ip, const char* gw, const char* sn, const char* dns) {
  StaticIp out;
  return validateStaticIp(ip, gw, sn, dns, out);
}

void test_parse_ipv4_valid() {
  uint32_t a = 0;
  TEST_ASSERT_TRUE(parseIpv4("10.10.0.11", a));
  TEST_ASSERT_EQUAL_HEX32(0x0A0A000B, a);
  TEST_ASSERT_TRUE(parseIpv4(" 192.168.1.1 ", a));   // surrounding whitespace trimmed
  TEST_ASSERT_EQUAL_HEX32(0xC0A80101, a);
  TEST_ASSERT_TRUE(parseIpv4("0.0.0.0", a));
  TEST_ASSERT_TRUE(parseIpv4("255.255.255.255", a));
}

void test_parse_ipv4_rejects_garbage() {
  uint32_t a = 0;
  const char* bad[] = {"", "10.10.0", "10.10.0.1.2", "10.10.0.256", "10..0.1", "10.10.0.-1",
                       "a.b.c.d", "10.10.0.1x", "010.10.0.1", "10.10.0. 1", "1e1.0.0.1", "+1.0.0.1"};
  for (auto s : bad) TEST_ASSERT_FALSE_MESSAGE(parseIpv4(s, a), s);
}

void test_valid_config_fills_out() {
  StaticIp out;
  TEST_ASSERT_EQUAL_STRING("", validateStaticIp("10.10.0.11", "10.10.0.1", "255.255.255.0", "1.1.1.1", out).c_str());
  TEST_ASSERT_EQUAL_HEX32(0x0A0A000B, out.ip);
  TEST_ASSERT_EQUAL_HEX32(0x0A0A0001, out.gateway);
  TEST_ASSERT_EQUAL_HEX32(0xFFFFFF00, out.subnet);
  TEST_ASSERT_EQUAL_HEX32(0x01010101, out.dns);
}

void test_dns_optional() {
  StaticIp out;
  TEST_ASSERT_EQUAL_STRING("", validateStaticIp("10.10.0.11", "10.10.0.1", "255.255.255.0", "", out).c_str());
  TEST_ASSERT_EQUAL_HEX32(0, out.dns);
}

void test_rejects_bad_fields() {
  TEST_ASSERT_NOT_EQUAL(0, v("", "10.10.0.1", "255.255.255.0", "").size());           // ip missing
  TEST_ASSERT_NOT_EQUAL(0, v("10.10.0.11", "", "255.255.255.0", "").size());           // gateway missing
  TEST_ASSERT_NOT_EQUAL(0, v("10.10.0.11", "10.10.0.1", "", "").size());               // subnet missing
  TEST_ASSERT_NOT_EQUAL(0, v("10.10.0.11", "10.10.0.1", "255.255.255.0", "x").size()); // bad dns
  TEST_ASSERT_NOT_EQUAL(0, v("10.10.0.11", "10.10.0.1", "255.255.255.0", "0.0.0.0").size());
}

void test_rejects_noncontiguous_or_extreme_masks() {
  TEST_ASSERT_NOT_EQUAL(0, v("10.10.0.11", "10.10.0.1", "255.0.255.0", "").size());
  TEST_ASSERT_NOT_EQUAL(0, v("10.10.0.11", "10.10.0.1", "0.0.0.0", "").size());
  TEST_ASSERT_NOT_EQUAL(0, v("10.10.0.1", "10.10.0.2", "255.255.255.255", "").size());
  TEST_ASSERT_NOT_EQUAL(0, v("10.10.0.1", "10.10.0.2", "255.255.255.254", "").size());
  TEST_ASSERT_EQUAL_STRING("", v("10.10.0.1", "10.10.0.2", "255.255.255.252", "").c_str());
}

void test_rejects_bad_host_addresses() {
  TEST_ASSERT_NOT_EQUAL(0, v("10.10.0.0", "10.10.0.1", "255.255.255.0", "").size());    // network addr
  TEST_ASSERT_NOT_EQUAL(0, v("10.10.0.255", "10.10.0.1", "255.255.255.0", "").size());  // broadcast
  TEST_ASSERT_NOT_EQUAL(0, v("127.0.0.5", "127.0.0.1", "255.0.0.0", "").size());        // loopback
  TEST_ASSERT_NOT_EQUAL(0, v("224.0.0.5", "224.0.0.1", "255.255.255.0", "").size());    // multicast
  TEST_ASSERT_NOT_EQUAL(0, v("0.0.0.5", "0.0.0.1", "255.255.255.0", "").size());        // "this" net
}

void test_gateway_must_be_on_subnet_and_distinct() {
  TEST_ASSERT_NOT_EQUAL(0, v("10.10.0.11", "10.10.1.1", "255.255.255.0", "").size());
  TEST_ASSERT_NOT_EQUAL(0, v("10.10.0.11", "10.10.0.11", "255.255.255.0", "").size());
  TEST_ASSERT_NOT_EQUAL(0, v("10.10.0.11", "10.10.0.255", "255.255.255.0", "").size());
  TEST_ASSERT_NOT_EQUAL(0, v("10.10.0.11", "10.10.0.0", "255.255.255.0", "").size());
}

void setUp() {}
void tearDown() {}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_parse_ipv4_valid);
  RUN_TEST(test_parse_ipv4_rejects_garbage);
  RUN_TEST(test_valid_config_fills_out);
  RUN_TEST(test_dns_optional);
  RUN_TEST(test_rejects_bad_fields);
  RUN_TEST(test_rejects_noncontiguous_or_extreme_masks);
  RUN_TEST(test_rejects_bad_host_addresses);
  RUN_TEST(test_gateway_must_be_on_subnet_and_distinct);
  return UNITY_END();
}
