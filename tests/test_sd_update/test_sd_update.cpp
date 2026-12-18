#include "sd_update.h"
#include <unity.h>

void setUp() {}
void tearDown() {}

static const char target[32] = "CYD-FRAME-1/cyd_28r";
void test_sd_target() {
    const char other[32] = "CYD-FRAME-1/cyd_28r_inv";
    const char raw[32] = {};
    TEST_ASSERT_TRUE(SDUpdate::compatible(target, target, 0x1e0000, 0x1e0000));
    TEST_ASSERT_FALSE(SDUpdate::compatible(other, target, 8192, 0x1e0000));
    TEST_ASSERT_FALSE(SDUpdate::compatible(raw, target, 8192, 0x1e0000));
}
void test_sd_size() {
    TEST_ASSERT_FALSE(SDUpdate::compatible(target, target, 0, 8192));
    TEST_ASSERT_FALSE(SDUpdate::compatible(target, target, 8191, 8192));
    TEST_ASSERT_FALSE(SDUpdate::compatible(target, target, 8208, 8192));
}
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_sd_target);
    RUN_TEST(test_sd_size);
    return UNITY_END();
}
