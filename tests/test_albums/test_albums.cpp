#include <unity.h>
#include "albums.h"
#include <algorithm>
void setUp() {}
void tearDown() {}
void dates() {
    TEST_ASSERT_TRUE(Albums::valid("2000-02-29 Spring"));
    TEST_ASSERT_TRUE(Albums::valid("2025-12-31 New Year"));
    for (auto id : {"1900-02-29 A", "2024-04-31 B", "2025-00-01 C", "2025-13-01 D",
                    "2025-03-00 A", "2025-01-01 ", "2025-01-01 ../A", "2025-01-01 A\nB"})
        TEST_ASSERT_FALSE(Albums::valid(id));
}
void order() {
    std::vector<std::string> ids{"2024-12-31 C", "2025-01-01 B", "2025-01-01 A"};
    std::sort(ids.begin(), ids.end(), Albums::newest);
    TEST_ASSERT_EQUAL_STRING("2025-01-01 A", ids.front().c_str());
    TEST_ASSERT_EQUAL_STRING("2024-12-31 C", ids.back().c_str());
}
void paths() {
    TEST_ASSERT_EQUAL_STRING("/a.JPG", Albums::photo("", "a.JPG").c_str());
    TEST_ASSERT_EQUAL_STRING("/albums/2026-03-01 Trip/a.jpeg", Albums::photo("2026-03-01 Trip", "a.jpeg").c_str());
    for (auto name : {"../a.jpg", "a.jpg.part", "a.jpg/", "a\\b.JPG", ".jpg"})
        TEST_ASSERT_TRUE(Albums::photo("", name).empty());
    TEST_ASSERT_TRUE(Albums::photo("../cache", "a.jpg").empty());
}
int main() {
    UNITY_BEGIN();
    RUN_TEST(dates);
    RUN_TEST(order);
    RUN_TEST(paths);
    return UNITY_END();
}
