#include <unity.h>
#include "gift.h"

void setUp() {}
void tearDown() {}

void test_default_expiry() {
    Gift::Plan plan;
    TEST_ASSERT_FALSE(plan.starts);
    TEST_ASSERT_EQUAL_UINT32(4320, plan.limit);
    TEST_ASSERT_EQUAL_UINT32(4319, plan.advance(4300, 19));
    TEST_ASSERT_EQUAL_UINT32(4320, plan.advance(4319, 1));
    TEST_ASSERT_EQUAL_UINT32(4320, plan.advance(4319, 5));
    TEST_ASSERT_EQUAL_UINT32(4320, plan.advance(4320, 1));
}

void test_gift_options() {
    Gift::Plan plan;
    TEST_ASSERT_TRUE(plan.parse("5x"));
    TEST_ASSERT_TRUE(plan.starts);
    TEST_ASSERT_EQUAL_UINT32(5, plan.limit);
    TEST_ASSERT_TRUE(plan.parse("1m"));
    TEST_ASSERT_FALSE(plan.starts);
    TEST_ASSERT_EQUAL_UINT32(1, plan.limit);
    TEST_ASSERT_TRUE(plan.parse("48h"));
    TEST_ASSERT_EQUAL_UINT32(2880, plan.limit);
}

void test_invalid_values() {
    Gift::Plan plan;
    const char *invalid[] = {"", "x", "0m", "-1h", "24", "1hh", "99999999999m", "8761h"};
    for (auto value : invalid) TEST_ASSERT_FALSE(plan.parse(value));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_default_expiry);
    RUN_TEST(test_gift_options);
    RUN_TEST(test_invalid_values);
    return UNITY_END();
}
