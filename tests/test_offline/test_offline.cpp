#include <unity.h>
#include "offline.h"
#include <cstring>

void setUp() {}
void tearDown() {}
struct Card {
    bool once = false, persistent = false, writable = true;
    bool exists(const char *p) {
        return !strcmp(p, "/offline_once.txt") ? once : persistent;
    }
    bool remove(const char *p) {
        if (!writable || strcmp(p, "/offline_once.txt")) return false;
        once = false;
        return true;
    }
};
void test_once_after_update() {
    Card sd;
    OfflineBoot boot;
    boot.wifiPreference = true;
    sd.once = true;
    boot.read(sd, false);
    TEST_ASSERT_TRUE(sd.once);
    TEST_ASSERT_FALSE(boot.wifi());
    TEST_ASSERT_TRUE(boot.read(sd, true));
    TEST_ASSERT_FALSE(sd.once);
    TEST_ASSERT_FALSE(boot.wifi());
    TEST_ASSERT_FALSE(boot.cache(true));
    boot.read(sd, true);
    TEST_ASSERT_TRUE(boot.wifi());
    TEST_ASSERT_TRUE(boot.cache(true));
}
void test_persistent_and_gift() {
    Card sd;
    OfflineBoot boot;
    boot.wifiPreference = true;
    sd.persistent = sd.once = true;
    boot.read(sd, true);
    boot.read(sd, true);
    TEST_ASSERT_FALSE(boot.wifi());
    TEST_ASSERT_TRUE(boot.wifiPreference);
    sd.persistent = false;
    boot.read(sd, true);
    TEST_ASSERT_TRUE(boot.wifi());
    boot.gift = true;
    TEST_ASSERT_FALSE(boot.wifi());
    TEST_ASSERT_TRUE(boot.cache(true));
    boot.gift = boot.wifiPreference = false;
    TEST_ASSERT_FALSE(boot.wifi());
    TEST_ASSERT_FALSE(boot.cache(false));
}
void test_readonly() {
    Card sd;
    sd.once = true;
    sd.writable = false;
    OfflineBoot boot;
    TEST_ASSERT_FALSE(boot.read(sd, true));
    TEST_ASSERT_TRUE(boot.card && sd.once);
}
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_once_after_update);
    RUN_TEST(test_persistent_and_gift);
    RUN_TEST(test_readonly);
    return UNITY_END();
}
