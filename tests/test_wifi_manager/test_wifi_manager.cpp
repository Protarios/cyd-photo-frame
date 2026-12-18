#include <unity.h>
#include "wifi_manager.h"
struct FakeRadio {
    int starts = 0;
    int result = -1;
    bool listening = false;
    int scanNetworks(bool async, bool hidden, bool passive, unsigned dwell) {
        ++starts;
        listening = passive;
        return -1;
    }
    int scanComplete() { return result; }
};

void test_scan_waits_for_completion() {
    FakeRadio radio;
    NetworkScan scan;
    int n;
    scan.begin(0);
    TEST_ASSERT_FALSE(scan.poll(radio, 299, n));
    TEST_ASSERT_EQUAL(0, radio.starts);
    TEST_ASSERT_FALSE(scan.poll(radio, 300, n));
    scan.begin(900);
    TEST_ASSERT_FALSE(scan.poll(radio, 4200, n));
    radio.result = 5;
    TEST_ASSERT_TRUE(scan.poll(radio, 4400, n));
    TEST_ASSERT_EQUAL(5, n);
    TEST_ASSERT_EQUAL(1, radio.starts);
    TEST_ASSERT_FALSE(scan.busy());
    TEST_ASSERT_FALSE(scan.poll(radio, 4500, n));
}

void test_scan_retries_then_stops() {
    FakeRadio radio;
    NetworkScan scan;
    int n;
    scan.begin(0);
    TEST_ASSERT_FALSE(scan.poll(radio, 300, n));
    radio.result = 0;
    TEST_ASSERT_FALSE(scan.poll(radio, 400, n));
    TEST_ASSERT_FALSE(scan.poll(radio, 899, n));
    TEST_ASSERT_EQUAL(1, radio.starts);
    TEST_ASSERT_FALSE(scan.poll(radio, 900, n));
    TEST_ASSERT_TRUE(radio.listening);
    radio.result = -2;
    TEST_ASSERT_FALSE(scan.poll(radio, 1000, n));
    TEST_ASSERT_FALSE(scan.poll(radio, 1500, n));
    TEST_ASSERT_FALSE(radio.listening);
    TEST_ASSERT_TRUE(scan.poll(radio, 1600, n));
    TEST_ASSERT_EQUAL(3, radio.starts);
    TEST_ASSERT_EQUAL(-2, n);
    TEST_ASSERT_FALSE(scan.busy());
}

void setUp(void) {
    // set stuff up here
}

void tearDown(void) {
    // clean stuff up here
}

void test_wifi_manager_stub(void) {
    WifiManager wm("myssid", "mypass");
    wm.begin(); // Should do nothing in native test except set state
    wm.update(); // Should do nothing
    
    TEST_ASSERT_EQUAL(WIFI_STATE_CONNECTED, wm.getState());
    TEST_ASSERT_EQUAL_STRING("127.0.0.1", wm.getIPAddress().c_str());
    TEST_ASSERT_EQUAL_STRING("cyd-photo-frame-mock", wm.getAPSSID().c_str());
}

void test_wifi_manager_stop(void) {
    WifiManager wm("myssid", "mypass");
    wm.stop();
    TEST_ASSERT_EQUAL(WIFI_STATE_STOPPED, wm.getState());
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_scan_waits_for_completion);
    RUN_TEST(test_scan_retries_then_stops);
    RUN_TEST(test_wifi_manager_stub);
    RUN_TEST(test_wifi_manager_stop);
    return UNITY_END();
}
