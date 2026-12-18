#include "startup.h"
#include <unity.h>
#include "file_cache.h"
void test_startup_options() {
    TEST_ASSERT_EQUAL(Startup::Normal, Startup::parse("Normal"));
    TEST_ASSERT_EQUAL(Startup::Smart, Startup::parse("Smart"));
    TEST_ASSERT_EQUAL(Startup::Cache, Startup::parse("Cache"));
    TEST_ASSERT_EQUAL(-1, Startup::parse(nullptr));
    TEST_ASSERT_EQUAL(-1, Startup::parse("other"));
    TEST_ASSERT_TRUE(Startup::validPhoto("/photo.JPG"));
    TEST_ASSERT_TRUE(Startup::validPhoto("/cache/test_320x240.raw"));
    TEST_ASSERT_FALSE(Startup::validPhoto("/cache/test_320x240.raw", false));
    TEST_ASSERT_FALSE(Startup::validPhoto("/boot/boot.jpg"));
    TEST_ASSERT_FALSE(Startup::validPhoto("/albums/../boot/boot.jpg"));
}

void test_smart_refresh() {
    FileCache photos;
    photos.addFile("/removed.jpg");
    photos.addFile("/keep.jpg");
    photos.setIndex(1);
    TEST_ASSERT_EQUAL(photos.size(), photos.findPath("/new.jpg"));
    photos.addFile("/new.jpg");
    std::bitset<1024> seen;
    seen.set(photos.findPath("/new.jpg"));
    seen.set(photos.findPath("/keep.jpg"));
    photos.retain(seen);
    TEST_ASSERT_EQUAL(2, photos.size());
    TEST_ASSERT_EQUAL_STRING("/keep.jpg", photos.getCurrent().c_str());
    TEST_ASSERT_EQUAL_STRING("/new.jpg", photos.getNext().c_str());
    photos.retain({});
    TEST_ASSERT_TRUE(photos.isEmpty());
    TEST_ASSERT_EQUAL(0, photos.getIndex());
}

void setUp(void) {
    // set stuff up here
}

void tearDown(void) {
    // clean stuff up here
}

void test_file_cache_empty(void) {
    FileCache cache(5);
    TEST_ASSERT_TRUE(cache.isEmpty());
    TEST_ASSERT_EQUAL_INT(0, cache.size());
    TEST_ASSERT_EQUAL_STRING("", cache.getCurrent().c_str());
    TEST_ASSERT_EQUAL_STRING("", cache.getNext().c_str());
    TEST_ASSERT_EQUAL_STRING("", cache.getPrevious().c_str());
}

void test_file_cache_add_and_navigate(void) {
    FileCache cache(3);
    TEST_ASSERT_TRUE(cache.addFile("/sd/1.jpg"));
    TEST_ASSERT_TRUE(cache.addFile("/sd/2.jpg"));
    TEST_ASSERT_TRUE(cache.addFile("/sd/3.jpg"));
    TEST_ASSERT_FALSE(cache.addFile("/sd/4.jpg")); // exceeds capacity

    TEST_ASSERT_EQUAL_INT(3, cache.size());
    TEST_ASSERT_EQUAL_STRING("/sd/1.jpg", cache.getCurrent().c_str());

    TEST_ASSERT_EQUAL_STRING("/sd/2.jpg", cache.getNext().c_str());
    TEST_ASSERT_EQUAL_STRING("/sd/3.jpg", cache.getNext().c_str());
    TEST_ASSERT_EQUAL_STRING("/sd/1.jpg", cache.getNext().c_str()); // wrap around

    TEST_ASSERT_EQUAL_STRING("/sd/3.jpg", cache.getPrevious().c_str()); // wrap backward
    TEST_ASSERT_EQUAL_STRING("/sd/2.jpg", cache.getPrevious().c_str());
}

void test_file_cache_clear(void) {
    FileCache cache(5);
    cache.addFile("1.jpg");
    cache.clear();
    TEST_ASSERT_TRUE(cache.isEmpty());
    TEST_ASSERT_EQUAL_INT(0, cache.size());
}

void test_file_cache_index(void) {
    FileCache cache(5);
    cache.addFile("1.jpg");
    cache.addFile("2.jpg");
    TEST_ASSERT_EQUAL_INT(0, cache.getIndex());
    TEST_ASSERT_TRUE(cache.setIndex(1));
    TEST_ASSERT_EQUAL_INT(1, cache.getIndex());
    TEST_ASSERT_FALSE(cache.setIndex(2)); // out of bounds
}

void test_file_cache_get_at(void) {
    FileCache cache(5);
    cache.addFile("1.jpg");
    cache.addFile("2.jpg");
    TEST_ASSERT_EQUAL_STRING("1.jpg", cache.getAt(0).c_str());
    TEST_ASSERT_EQUAL_STRING("2.jpg", cache.getAt(1).c_str());
    TEST_ASSERT_EQUAL_STRING("", cache.getAt(2).c_str()); // out of bounds
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_startup_options);
    RUN_TEST(test_smart_refresh);
    RUN_TEST(test_file_cache_empty);
    RUN_TEST(test_file_cache_add_and_navigate);
    RUN_TEST(test_file_cache_clear);
    RUN_TEST(test_file_cache_index);
    RUN_TEST(test_file_cache_get_at);
    return UNITY_END();
}
