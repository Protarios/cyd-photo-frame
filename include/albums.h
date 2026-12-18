#pragma once
#include <cstdlib>
class WebServer;
#include <string>
#include <vector>
#include <cstring>
#include <strings.h>

namespace Albums {
constexpr unsigned limit = 48;
inline bool component(const std::string &s) {
    if (s.empty() || s.front() == ' ' || s.back() == ' ' || s.back() == '.') return false;
    for (unsigned char c : s)
        if (c < 32 || c == 127 || strchr("\\/:*?\"<>|", c)) return false;
    return true;
}
inline bool valid(const std::string &s) {
    if (s.size() < 12 || s.size() > 59 || s[10] != ' ' || !component(s.substr(11))) return false;
    for (int i = 0; i < 10; ++i) {
        if (i == 4 || i == 7) { if (s[i] != '-') return false; }
        else if (s[i] < '0' || s[i] > '9') return false;
    }
    int year = atoi(s.c_str()), month = atoi(s.c_str()+5), day = atoi(s.c_str()+8);
    static const int days[] = {0,31,28,31,30,31,30,31,31,30,31,30,31};
    bool leap = year%4 == 0 && (year%100 != 0 || year%400 == 0);
    return year && month && month <= 12 && day && day <= days[month] + (month == 2 && leap);
}
inline bool newest(const std::string &a, const std::string &b) {
    int date = a.compare(0, 10, b, 0, 10);
    return date ? date > 0 : a < b;
}
inline bool jpeg(const std::string &name) {
    auto dot = name.find_last_of('.');
    return dot != std::string::npos && dot > 0 &&
        (!strcasecmp(name.c_str()+dot, ".jpg") || !strcasecmp(name.c_str()+dot, ".jpeg"));
}
inline std::string directory(const std::string &id) {
    return id.empty() ? "/" : "/albums/" + id;
}
inline std::string photo(const std::string &id, const std::string &name) {
    if ((!id.empty() && !valid(id)) || !component(name) || !jpeg(name) || name.size() > 160) return {};
    return id.empty() ? "/" + name : directory(id) + "/" + name;
}

#ifndef NATIVE_TEST
extern std::string active, selected;
std::vector<std::string> list();
void load();
void routes(WebServer *server);
bool exists(const std::string &id);
void invalidate(const std::string &path);
bool select(const std::string &id);
void populate();
void openPicker();
bool pickerFinished();
std::string cachePath(const std::string &path, int width, int height);
#endif
}
