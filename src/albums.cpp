#include "offline.h"
#ifndef NATIVE_TEST
#include "albums.h"
#include "config/config.h"
#include "file_cache.h"
#include <algorithm>
#include <Preferences.h>
#include <SD.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <mbedtls/sha256.h>

extern FileCache fileCache;
extern bool bootFromCache;
namespace Albums {
std::string active, selected;

std::vector<std::string> list() {
    std::vector<std::string> ids;
    if (!SD.exists("/albums")) return ids;
    File root = SD.open("/albums");
    if (!root || !root.isDirectory()) return ids;
    while (File f = root.openNextFile()) {
        if (f.isDirectory() && valid(f.name())) {
            std::string id = f.name();
            auto pos = std::lower_bound(ids.begin(), ids.end(), id, newest);
            ids.insert(pos, id);
            if (ids.size() > limit) ids.pop_back();
        }
        yield();
    }
    return ids;
}

bool exists(const std::string &id) {
    if (id.empty()) return true;
    if (!valid(id)) return false;
    auto ids = list();
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

bool select(const std::string &id) {
    if (!exists(id)) return false;
    Preferences prefs;
    if (!prefs.begin("settings", false)) return false;
    if (id.empty()) return !prefs.isKey("album") || prefs.remove("album");
    return prefs.putString("album", id.c_str()) == id.size();
}

void load() {
    Preferences prefs;
    if (prefs.begin("settings", true)) active = prefs.getString("album", DEFAULT_ALBUM).c_str();
    if (!exists(active)) active.clear();
    selected = active;
}

// Flat cache for the existing cleanup pass. Album files are excluded from legacy RAW scans.
std::string cachePath(const std::string &path, int width, int height) {
    bool album = path.find('/', 1) != std::string::npos;
    std::string base;
    if (album) {
        unsigned char digest[32];
        mbedtls_sha256_ret(reinterpret_cast<const unsigned char*>(path.data()), path.size(), digest, 0);
        const char hex[] = "0123456789abcdef";
        for (int i = 0; i < 16; ++i) {
            base += hex[digest[i] >> 4];
            base += hex[digest[i] & 15];
        }
    } else {
        base = path.substr(0, path.find_last_of('.'));
        if (!base.empty() && base[0] == '/') base.erase(0, 1);
    }
    return "/cache/" + base + "_" + std::to_string(width) + "x" + std::to_string(height)
        + (album ? ".alb" : ".raw");
}

static bool scan(const std::string &dir, bool raw) {
    File root = SD.open(dir.c_str());
    if (!root || !root.isDirectory()) return true;
    while (File f = root.openNextFile()) {
        yield();
        if (f.isDirectory()) continue;
        std::string name = f.name();
        if (raw ? name.size() <= 4 || strcasecmp(name.c_str()+name.size()-4, ".raw") : !jpeg(name)) continue;
        if (ESP.getFreeHeap() < 24000 || !fileCache.addFile(f.path())) {
            Serial.println("[Albums] Slideshow capacity reached");
            return false;
        }
    }
    return true;
}

void populate() {
    fileCache.clear();
    if (!active.empty()) {
        scan(directory(active), false);
        return;
    }
    bool cache = offlineBoot().cache(bootFromCache);
    if (!scan(cache ? "/cache" : "/", cache)) return;
    for (const auto &id : list()) if (!scan(directory(id), false)) break;
}

void invalidate(const std::string &path) {
    for (auto width : {240, 320, 480}) {
        for (auto height : {240, 320, 480}) {
            if (width == height || (width != 320 && height != 320)) continue;
            auto cache = cachePath(path, width, height);
            if (SD.exists(cache.c_str())) SD.remove(cache.c_str());
        }
    }
}

static void catalog(WebServer &s) {
    // Stream one directory entry at a time instead of retaining the library in RAM.
    s.sendHeader("Cache-Control", "no-store");
    s.setContentLength(CONTENT_LENGTH_UNKNOWN);
    s.send(200, "application/json", "");
    auto ids = list();
    ids.insert(ids.begin(), "");
    s.sendContent("[");
    bool first = true;
    for (auto &id : ids) {
        if (!first) s.sendContent(",");
        first = false;
        JsonDocument doc;
        doc["id"] = id.c_str();
        doc["active"] = id == active;
        String line;
        serializeJson(doc, line);
        line.remove(line.length()-1);
        s.sendContent(line + ",\"photos\":[");
        File dir = SD.open(directory(id).c_str());
        bool comma = false;
        while (File f = dir.openNextFile()) {
            yield();
            if (f.isDirectory() || !jpeg(f.name())) continue;
            JsonDocument name;
            name.set(String(f.name()));
            String value;
            serializeJson(name, value);
            if (comma) s.sendContent(",");
            s.sendContent(value);
            comma = true;
        }
        s.sendContent("]}");
    }
    s.sendContent("]");
    s.sendContent("");
}

static void manage(WebServer &s) {
    auto error = [&](const char *why) { s.send(400, "text/plain", why); };
    if (!s.hasArg("album")) return error("Missing album");
    std::string id = s.arg("album").c_str(), target = s.arg("target").c_str();
    String op = s.arg("op");
    if (!exists(id)) return error("Unknown album");
    auto from = directory(id), to = directory(target);
    if (op == "play") {
        if (!select(id)) return error("Could not save selection");
        s.send(200, "text/plain", "Restarting");
        delay(400);
        ESP.restart();
        return;
    }
    if (op == "create" || op == "rename") {
        if (!valid(target)) return error("Check the date and name (48 bytes maximum)");
        if (SD.exists(to.c_str())) return error("Album already exists");
        if (op == "create") {
            if (list().size() >= limit) return error("Album limit reached");
            if (!SD.exists("/albums") && !SD.mkdir("/albums")) return error("Cannot create /albums");
            if (!SD.mkdir(to.c_str())) return error("Cannot create album");
        } else {
            if (id.empty() || !SD.rename(from.c_str(), to.c_str())) return error("Cannot rename album");
            File renamed = SD.open(to.c_str());
            while (File f = renamed.openNextFile()) {
                if (f.isDirectory() || !jpeg(f.name())) continue;
                invalidate(from + "/" + f.name());
                invalidate(f.path());
                yield();
            }
            renamed.close();
            if (active == id) { active = selected = target; select(target); }
        }
    } else if (op == "delete") {
        if (id.empty() || !SD.rmdir(from.c_str())) return error("Only empty albums can be removed");
        if (active == id) { active.clear(); selected.clear(); select(""); }
    } else if (op == "move") {
        if (!s.hasArg("target") || !exists(target)) return error("Unknown destination");
        std::string name = s.arg("file").c_str();
        auto src = photo(id, name), dst = photo(target, name);
        if (src.empty() || dst.empty() || SD.exists(dst.c_str())) return error("Invalid name or duplicate photo");
        File f = SD.open(src.c_str());
        if (!f || f.isDirectory()) return error("Photo not found");
        f.close();
        if (!SD.rename(src.c_str(), dst.c_str())) return error("Cannot move photo");
        invalidate(src);
        invalidate(dst);
    } else return error("Unknown command");
    s.send(200, "text/plain", "OK");
}

void routes(WebServer *s) {
    s->on("/api/albums", HTTP_GET, [s]() { catalog(*s); });
    s->on("/api/albums", HTTP_POST, [s]() { manage(*s); });
}
}
#endif
