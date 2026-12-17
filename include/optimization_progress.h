#pragma once
#include <stddef.h>

namespace Optimization {
// Only the caller that finished writing the last file can report 100%.
inline unsigned progress(size_t completed, size_t total, unsigned row, unsigned height) {
    if (!total) return 0;
    if (completed >= total) return 100;
    unsigned fraction = !height ? 0 : row >= height ? 99 : row * 100 / height;
    return (completed * 100 + fraction) / total;
}
}
