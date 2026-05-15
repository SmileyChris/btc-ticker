#include <unity.h>
#include <string.h>
#include "../../src/format.h"

void setUp(void) {}
void tearDown(void) {}

void test_formatChange_positive(void) {
    char buf[16];
    formatChange(buf, sizeof(buf), 2.3);
    TEST_ASSERT_EQUAL_STRING("\x80""2.3%", buf);
}

void test_formatChange_negative(void) {
    char buf[16];
    formatChange(buf, sizeof(buf), -0.4);
    TEST_ASSERT_EQUAL_STRING("\x81""0.4%", buf);
}

void test_formatChange_zero(void) {
    char buf[16];
    formatChange(buf, sizeof(buf), 0.0);
    TEST_ASSERT_EQUAL_STRING("\x80""0.0%", buf);
}

void test_formatChange_rounds(void) {
    char buf[16];
    formatChange(buf, sizeof(buf), 2.349);
    TEST_ASSERT_EQUAL_STRING("\x80""2.3%", buf);
}

void test_formatTicker_basic(void) {
    char buf[48];
    formatTicker(buf, sizeof(buf), 109234.0, 67234.0, 2.9);
    TEST_ASSERT_EQUAL_STRING("BTC \x80""2.9%  NZ$\x82""109\x82""k   USD\x82""67\x82""k", buf);
}

void test_formatTicker_rounds_thousands(void) {
    char buf[48];
    formatTicker(buf, sizeof(buf), 109678.0, 95345.0, -1.2);
    TEST_ASSERT_EQUAL_STRING("BTC \x81""1.2%  NZ$\x82""110\x82""k   USD\x82""95\x82""k", buf);
}

void test_formatTicker_zero(void) {
    char buf[48];
    formatTicker(buf, sizeof(buf), 0.0, 0.0, 0.0);
    TEST_ASSERT_EQUAL_STRING("BTC \x80""0.0%  NZ$\x82""0\x82""k   USD\x82""0\x82""k", buf);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_formatChange_positive);
    RUN_TEST(test_formatChange_negative);
    RUN_TEST(test_formatChange_zero);
    RUN_TEST(test_formatChange_rounds);
    RUN_TEST(test_formatTicker_basic);
    RUN_TEST(test_formatTicker_rounds_thousands);
    RUN_TEST(test_formatTicker_zero);
    return UNITY_END();
}
