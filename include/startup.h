#pragma once
#include <string>
#include <cstring>
#include <strings.h>
#include "config/config.h"

namespace Startup {
enum Mode { Normal, Cache, Smart };
constexpr const char *names[] = {"Normal", "Cache", "Smart"};
inline int parse(const char *s) {
    for (int i = 0; i < 3; ++i) if (s && !strcmp(names[i], s)) return i;
    return -1;
}
inline bool validPhoto(const std::string &path, bool raw = true) {
    if (path.size() < 6 || path.size() > 255 || path.front() != '/' ||
        path.find("/.") != std::string::npos || path.find("//") != std::string::npos ||
        path.find_first_of("\\\r\n:") != std::string::npos) return false;
    auto dot = path.rfind('.');
    if (dot == std::string::npos) return false;
    auto ext = path.c_str() + dot;
    if (raw && !strcasecmp(ext, ".raw")) return path.find("/cache/") == 0;
    return (!strcasecmp(ext, ".jpg") || !strcasecmp(ext, ".jpeg")) &&
           (path.find('/', 1) == std::string::npos || path.find("/albums/") == 0);
}
#ifndef NATIVE_TEST
extern bool smart;
extern std::string photo;
int mode();
void setMode(int value);
bool choose(const std::string &value);
bool restore();
void beginScan();
void tick();
extern bool converting, interruptible;
bool install(const char *path, int width, int height);
bool showFolder(int width, int height, int theme, bool gift = false);
inline const char *photoMode() {
    return photo.empty() ? "Status" : photo == "Folder" ? "Folder" : "Current";
}
#endif
}
