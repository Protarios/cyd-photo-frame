#pragma once
#include <stdint.h>

namespace Gift {
struct Plan {
    uint32_t limit = 72 * 60;
    bool starts = false;

    bool parse(const char *s) {
        uint32_t n = 0;
        while (*s >= '0' && *s <= '9') {
            n = n * 10 + (*s++ - '0');
            if (n > 525600) return false;
        }
        if (!n || !*s || s[1]) return false;
        if (*s != 'm' && *s != 'h' && *s != 'x') return false;
        if (*s == 'h' && n > 8760) return false;
        starts = *s == 'x';
        limit = *s == 'h' ? n * 60 : n;
        return true;
    }

    uint32_t advance(uint32_t used, uint32_t delta) const {
        return used >= limit || delta >= limit - used ? limit : used + delta;
    }
};
bool prepare();
bool active();
void shown();
void tick();
}
