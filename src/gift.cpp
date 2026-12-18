#include "gift.h"
#include <Arduino.h>
#include <Preferences.h>
#include <SD.h>

namespace Gift {
static Preferences prefs;
static Plan plan;
static uint32_t used, checkpoint;
static bool running, ready;
static const char *key;

bool prepare() {
    if (!SD.exists("/boot/gift.jpg")) return false;
    if (SD.exists("/boot/gift.txt")) {
        File f = SD.open("/boot/gift.txt");
        String value = f && f.size() <= 32 ? f.readString() : String("");
        value.trim();
        if (!plan.parse(value.c_str())) {
            Serial.println("[Gift] Invalid gift.txt, using permanent image");
            return true;
        }
    }
    if (!prefs.begin("gift", false)) return true;
    // Keep a short test plan independent of the final deployment.
    static char name[16];
    snprintf(name, sizeof(name), "%c%u", plan.starts ? 'x' : 'm', unsigned(plan.limit));
    key = name;
    used = prefs.getUInt(key, 0);
    ready = true;
    Serial.printf("[Gift] %u/%u %s used\n", unsigned(used), unsigned(plan.limit),
                  plan.starts ? "starts" : "minutes");
    return true;
}

bool active() { return ready && used < plan.limit; }

static void save(uint32_t delta) {
    used = plan.advance(used, delta);
    if (!prefs.putUInt(key, used)) Serial.println("[Gift] Could not save progress");
}

void shown() {
    if (!active()) return;
    if (plan.starts) save(1);
    else {
        checkpoint = millis();
        running = true;
    }
}

void tick() {
    if (!running) return;
    uint32_t minutes = (millis() - checkpoint) / 60000UL;
    if (!minutes) return;
    checkpoint += minutes * 60000UL;
    save(minutes);
    running = active();
}
}
