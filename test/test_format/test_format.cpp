#include <unity.h>
#include <string.h>
#include "../../src/format.h"

void setUp(void) {}
void tearDown(void) {}

void test_formatPrice_basic(void) {
    char buf[16];
    formatPrice(buf, sizeof(buf), 67234.0);
    TEST_ASSERT_EQUAL_STRING("NZ$\x82""67,234", buf);
}

void test_formatPrice_rounds(void) {
    char buf[16];
    formatPrice(buf, sizeof(buf), 67234.56);
    TEST_ASSERT_EQUAL_STRING("NZ$\x82""67,235", buf);
}

void test_formatPrice_six_digits(void) {
    char buf[16];
    formatPrice(buf, sizeof(buf), 100000.0);
    TEST_ASSERT_EQUAL_STRING("NZ$\x82""100,000", buf);
}

void test_formatPrice_zero(void) {
    char buf[16];
    formatPrice(buf, sizeof(buf), 0.0);
    TEST_ASSERT_EQUAL_STRING("NZ$\x82""0", buf);
}

void test_formatPrice_small(void) {
    char buf[16];
    formatPrice(buf, sizeof(buf), 42.0);
    TEST_ASSERT_EQUAL_STRING("NZ$\x82""42", buf);
}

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

void test_formatTicker(void) {
    char buf[48];
    formatTicker(buf, sizeof(buf), 67234.0, 2.3);
    TEST_ASSERT_EQUAL_STRING("BTC NZ$\x82""67,234  \x80""2.3%   ", buf);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_formatPrice_basic);
    RUN_TEST(test_formatPrice_rounds);
    RUN_TEST(test_formatPrice_six_digits);
    RUN_TEST(test_formatPrice_zero);
    RUN_TEST(test_formatPrice_small);
    RUN_TEST(test_formatChange_positive);
    RUN_TEST(test_formatChange_negative);
    RUN_TEST(test_formatChange_zero);
    RUN_TEST(test_formatChange_rounds);
    RUN_TEST(test_formatTicker);
    return UNITY_END();
}
