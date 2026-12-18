#ifndef NATIVE_TEST
#include "albums.h"
#include "startup.h"
#include "file_cache.h"
#include <Arduino.h>
#include <SD.h>
#include <MD5Builder.h>
#include <bitset>
#include "touch_manager.h"

extern int currentThemeFlavor;
extern FileCache fileCache;
extern bool bootFromCache, bypassOptimization;
extern std::string getCachePath(const std::string&);
extern bool renderRawImage(const char*);
extern bool renderScaledJpg(const char*);
extern bool generateCache(const char*, const char*);
namespace Startup {
bool smart = DEFAULT_SMART_BOOT;
bool converting = false;
bool interruptible = false;
std::string photo = DEFAULT_BOOT_PHOTO;
int mode() { return smart ? Smart : bootFromCache ? Cache : Normal; }
void setMode(int value) {
    smart = value == Smart;
    bootFromCache = value == Cache;
}
bool choose(const std::string &value) {
    if (value == "Folder") { photo = value; return true; }
    auto path = value == "Current" ? fileCache.getCurrent() : value == "Status" ? "" : value;
    if (value != "Status" && (!validPhoto(path) || !SD.exists(path.c_str()))) return false;
    photo = path;
    return true;
}

static const char *jpg = "/boot/boot.jpg";
static const char *backup = "/boot/boot.bak";
static std::string folderRaw(int width, int height) {
    return "/boot/boot_" + std::to_string(width) + "x" + std::to_string(height) + ".raw";
}

static String imageKey(const char *path, int theme) {
    File src = SD.open(path);
    if (!src || !src.size()) return "";
    MD5Builder checksum;
    checksum.begin();
    if (!checksum.addStream(src, src.size())) return "";
    checksum.calculate();
    return checksum.toString() + "-" + String(theme);
}

static bool convert(const char *path, const std::string &raw) {
    converting = true;
    bool ok = generateCache(path, raw.c_str());
    converting = false;
    return ok;
}

static void saveKey(const std::string &raw, const String &key) {
    File f = SD.open((raw + ".sig").c_str(), FILE_WRITE);
    if (f) f.print(key);
}

bool install(const char *path, int width, int height) {
    auto raw = folderRaw(width, height);
    auto staged = raw + ".new";
    String key = imageKey(path, currentThemeFlavor);
    if (!key.length() || !convert(path, staged)) return false;
    // Keep the previous original until the entire new JPEG has decoded.
    bool hadOld = SD.exists(jpg);
    if (hadOld) {
        if (SD.exists(backup)) SD.remove(backup);
        if (!SD.rename(jpg, backup)) return false;
    }
    if (!SD.rename(path, jpg)) {
        if (hadOld) SD.rename(backup, jpg);
        return false;
    }
    if (SD.exists(raw.c_str())) SD.remove(raw.c_str());
    if (!SD.rename(staged.c_str(), raw.c_str())) {
        SD.remove(jpg);
        if (hadOld) SD.rename(backup, jpg);
        return false;
    }
    saveKey(raw, key);
    if (SD.exists(backup)) SD.remove(backup);
    return true;
}

bool showFolder(int width, int height, int theme) {
    auto raw = folderRaw(width, height);
    auto sig = raw + ".sig";
    if (!SD.exists("/boot")) SD.mkdir("/boot");
    if (!SD.exists(jpg) && SD.exists(backup)) SD.rename(backup, jpg);
    bool valid = false;
    if (SD.exists(raw.c_str())) {
        File f = SD.open(raw.c_str());
        valid = f && f.size() == size_t(width * height * 2);
    }
    if (!SD.exists(jpg)) return valid && renderRawImage(raw.c_str());
    String key = imageKey(jpg, theme);
    if (!key.length()) return false;
    if (valid && SD.exists(sig.c_str())) {
        File f = SD.open(sig.c_str());
        if (f && f.size() == key.length() && f.readString() == key && renderRawImage(raw.c_str())) return true;
    }
    if (!convert(jpg, raw)) return renderScaledJpg(jpg);
    saveKey(raw, key);
    return renderRawImage(raw.c_str());
}

// The snapshot is disposable. Only promote a fully written file, and never
// use its paths to delete originals. A different album gets a fresh scan.
static const char *indexPath = "/cache/smart.idx";
static const char *tempPath = "/cache/smart.new";
static std::string scope() { return Albums::active; }
static std::vector<std::string> directories() {
    if (!Albums::active.empty()) return {Albums::directory(Albums::active)};
    std::vector<std::string> paths{"/"};
    for (const auto &id : Albums::list()) paths.push_back(Albums::directory(id));
    return paths;
}
static std::string header() { return "CYD1:" + scope(); }
static std::bitset<1024> seen;
static std::vector<std::string> dirs;
static size_t nextDir, nextPhoto;
static File dir;
static std::string scanning;
static bool scanningDirs, optimizing;
static unsigned long nextStep;

bool restore() {
    if (!smart || !SD.exists(indexPath)) return false;
    File f = SD.open(indexPath);
    char line[260];
    auto readLine = [&]() {
        size_t len = f.readBytesUntil('\n', line, sizeof(line)-1);
        line[len] = 0;
        return len && len < sizeof(line)-1 && strlen(line) == len;
    };
    if (!f || !readLine() || line != header()) return false;
    fileCache.clear();
    while (f.available() && readLine()) {
        if (!strcmp(line, "END")) return !fileCache.isEmpty();
        if (!validPhoto(line, false) || ESP.getFreeHeap() < 24000 || !fileCache.addFile(line)) break;
    }
    fileCache.clear();
    return false;
}

static void saveList() {
    File out = SD.open(tempPath, FILE_WRITE);
    if (!out) return;
    auto put = [&](const std::string &s) {
        return out.print(s.c_str()) == s.size() && out.write('\n') == 1;
    };
    if (!put(header())) return;
    for (size_t i = 0; i < fileCache.size(); ++i)
        if (!put(fileCache.getAt(i))) return;
    if (!put("END")) return;
    out.close();
    if (SD.exists(indexPath)) SD.remove(indexPath);
    SD.rename(tempPath, indexPath);
}

void beginScan() {
    dir.close();
    dirs.clear();
    scanningDirs = smart;
    optimizing = false;
    scanning = scope();
    nextDir = nextPhoto = 0;
    seen.reset();
    nextStep = millis() + 250;
}

// Run only between slideshow frames. Keep one list in RAM and mark entries
// found on disk, then compact the list while preserving the displayed photo.
void tick() {
    if (!smart || (!scanningDirs && !optimizing)) return;
    if (scanning != scope()) beginScan();
    if ((int32_t)(millis() - nextStep) < 0) return;
    if (scanningDirs) {
        if (dirs.empty()) dirs = directories();
        if (!dir && nextDir < dirs.size()) {
            dir = SD.open(dirs[nextDir++].c_str());
            if (!dir || !dir.isDirectory()) { dir.close(); scanningDirs = false; return; }
        }
        if (dir) {
            for (int j = 0; j < 5; ++j) {
                File f = dir.openNextFile();
                if (!f) { dir.close(); break; }
                if (f.isDirectory() || !validPhoto(f.path(), false)) continue;
                size_t i = fileCache.findPath(f.path());
                if (i == fileCache.size() && (ESP.getFreeHeap() < 24000 || !fileCache.addFile(f.path()))) continue;
                if (i < seen.size()) seen.set(i);
            }
            return;
        }
        scanningDirs = false;
        dirs.clear();
        fileCache.retain(seen);
        saveList();
        optimizing = !bypassOptimization;
        Serial.printf("[Smart] Found %zu photos\n", fileCache.size());
        return;
    }
    if (nextPhoto >= fileCache.size() || bypassOptimization) { optimizing = false; return; }
    auto path = fileCache.getAt(nextPhoto++);
    if (!validPhoto(path, false)) return;
    File src = SD.open(path.c_str());
    if (!src) return;
    // FAT timestamps alone are unreliable on an ESP32 without a clock.
    uint32_t stamp[] = {uint32_t(src.size()), uint32_t(src.getLastWrite())};
    src.close();
    auto cache = getCachePath(path);
    auto info = cache + ".sig";
    if (SD.exists(cache.c_str()) && SD.exists(info.c_str())) {
        File meta = SD.open(info.c_str());
        uint32_t previous[2];
        if (meta && meta.read((uint8_t*)previous, sizeof(previous)) == sizeof(previous)
            && !memcmp(previous, stamp, sizeof(stamp))) return;
    }
    interruptible = converting = true;
    bool ok = generateCache(path.c_str(), cache.c_str());
    interruptible = converting = false;
    if (ok) {
        File meta = SD.open(info.c_str(), FILE_WRITE);
        if (meta) meta.write((uint8_t*)stamp, sizeof(stamp));
    } else if (TouchManager::isTouched()) --nextPhoto;
    nextStep = millis() + 250;
}
}
#endif
