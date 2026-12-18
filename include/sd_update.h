#pragma once
#include <cstring>
#include <cstddef>

namespace SDUpdate {
inline bool compatible(const char *header, const char *target, size_t size, size_t capacity) {
    return size >= 4096 && size <= capacity && size % 16 == 0 &&
           !memcmp(header, target, 32);
}
bool check();
}
