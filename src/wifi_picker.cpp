#ifndef NATIVE_TEST
#include "wifi_picker.h"
#include "network_scan.h"
#include "lvgl_manager.h"
#include "settings_pin.h"
#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>

namespace WifiPicker {
// One-shot boot without the normal WiFi manager, AP, MQTT or web server.
static RTC_NOINIT_ATTR uint32_t request;
static constexpr uint32_t key = 0x57494631;
bool requested() {
    bool active = esp_reset_reason() == ESP_RST_SW && request == key;
    request = 0;
    return active;
}

static void start() {
    request = key;
    ESP.restart();
}

lv_obj_t *button(lv_obj_t *parent, bool portal) {
    auto btn = lv_btn_create(parent);
    lv_obj_set_size(btn, portal ? 112 : 194, 40);
    auto label = lv_label_create(btn);
    lv_label_set_text(label, portal ? "Join WiFi" : "Join WiFi (restart)");
    lv_obj_center(label);
    if (portal) {
        lv_obj_add_event_cb(btn, [](lv_event_t *) {
            SettingsPin::request(start, nullptr);
        }, LV_EVENT_CLICKED, nullptr);
    } else {
        lv_obj_add_event_cb(btn, [](lv_event_t *) { start(); }, LV_EVENT_CLICKED, nullptr);
    }
    return btn;
}

enum class Action { Wait, Scan, Select, Connect, Restart };
static Action action;
static lv_obj_t *screen, *input;
static String ssid;
static bool secured;

static void tick() {
    LVGLManager::handle();
    delay(10);
}

static void clearPage() {
    lv_obj_clean(screen);
    input = nullptr;
    action = Action::Wait;
}

static lv_obj_t *heading(const char *text) {
    auto label = lv_label_create(screen);
    lv_obj_set_width(label, LV_PCT(96));
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 5);
    return label;
}

static void control(const char *text, int x, Action next) {
    auto btn = lv_btn_create(screen);
    lv_obj_set_size(btn, 106, 36);
    lv_obj_align(btn, LV_ALIGN_BOTTOM_MID, x, -5);
    auto label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    lv_obj_add_event_cb(btn, [](lv_event_t *e) {
        action = static_cast<Action>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
    }, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<uintptr_t>(next)));
}

static void scan() {
    clearPage();
    auto title = heading("Scanning 2.4 GHz...");
    control("Cancel", -56, Action::Restart);
    NetworkScan search;
    search.begin(millis());
    unsigned lastAttempt = 0;
    int n = 0;
    while (action == Action::Wait && !search.poll(WiFi, millis(), n)) {
        if (search.attempt() != lastAttempt) {
            lastAttempt = search.attempt();
            lv_label_set_text_fmt(title, "Scanning 2.4 GHz (%u/3)", lastAttempt);
        }
        tick();
    }
    if (action != Action::Wait) return;
    Serial.printf("[WiFi] Picker scan %u: %d networks\n", search.attempt(), n);
    auto list = lv_list_create(screen);
    lv_obj_set_size(list, LV_PCT(98), LVGLManager::getHeight() - 76);
    lv_obj_align(list, LV_ALIGN_TOP_MID, 0, 27);
    lv_obj_set_style_pad_all(list, 2, 0);
    unsigned shown = 0;
    for (int i = 0; i < n && shown < 20; ++i) {
        String name = WiFi.SSID(i);
        if (!name.length() || WiFi.encryptionType(i) == WIFI_AUTH_WPA2_ENTERPRISE) continue;
        bool duplicate = false;
        for (int j = 0; j < i; ++j) {
            if (WiFi.SSID(j) == name && WiFi.encryptionType(j) == WiFi.encryptionType(i)) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) continue;
        if (WiFi.encryptionType(i) == WIFI_AUTH_OPEN) name = String("[Open] ") + name;
        auto row = lv_list_add_btn(list, LV_SYMBOL_WIFI, name.c_str());
        lv_obj_set_height(row, 39);
        lv_obj_add_event_cb(row, [](lv_event_t *e) {
            int index = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
            ssid = WiFi.SSID(index);
            secured = WiFi.encryptionType(index) != WIFI_AUTH_OPEN;
            action = Action::Select;
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        ++shown;
    }
    lv_label_set_text(title, shown ? "Choose WiFi" : n < 0 ? "Scan failed" : "No networks found");
    control("Rescan", 56, Action::Scan);
}

static void selectNetwork() {
    clearPage();
    WiFi.scanDelete();
    heading(ssid.c_str());
    control("Back", -56, Action::Scan);
    control("Connect", 56, Action::Connect);
    if (!secured) {
        auto label = lv_label_create(screen);
        lv_label_set_text(label, "Open network\nNo password required");
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(label);
        return;
    }
    input = lv_textarea_create(screen);
    lv_textarea_set_one_line(input, true);
    lv_textarea_set_password_mode(input, true);
    lv_textarea_set_password_show_time(input, 0);
    lv_textarea_set_max_length(input, 64);
    lv_textarea_set_placeholder_text(input, "WiFi password");
    lv_obj_set_style_pad_all(input, 5, 0);
    lv_obj_set_size(input, LVGLManager::getWidth() - 78, 33);
    lv_obj_align(input, LV_ALIGN_TOP_LEFT, 5, 26);
    auto toggle = lv_btn_create(screen);
    lv_obj_set_size(toggle, 63, 33);
    lv_obj_align(toggle, LV_ALIGN_TOP_RIGHT, -5, 26);
    auto caption = lv_label_create(toggle);
    lv_label_set_text(caption, "Show");
    lv_obj_center(caption);
    lv_obj_add_event_cb(toggle, [](lv_event_t *event) {
        bool reveal = lv_textarea_get_password_mode(input);
        lv_textarea_set_password_mode(input, !reveal);
        auto label = static_cast<lv_obj_t *>(lv_event_get_user_data(event));
        lv_label_set_text(label, reveal ? "Hide" : "Show");
    }, LV_EVENT_CLICKED, caption);
    auto kb = lv_keyboard_create(screen);
    lv_obj_set_size(kb, LV_PCT(100), LVGLManager::getHeight() - 106);
    lv_obj_align(kb, LV_ALIGN_TOP_MID, 0, 61);
    lv_obj_set_style_pad_all(kb, 1, 0);
    lv_obj_set_style_pad_gap(kb, 2, 0);
    lv_keyboard_set_textarea(kb, input);
    lv_obj_add_event_cb(kb, [](lv_event_t *) { action = Action::Connect; }, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(input, [](lv_event_t *) { action = Action::Connect; }, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(kb, [](lv_event_t *) { action = Action::Scan; }, LV_EVENT_CANCEL, nullptr);
}

static bool saveNetwork(const String &pass) {
    Preferences prefs;
    if (!prefs.begin("settings", false)) return false;
    // An empty password is valid for open networks.
    prefs.putString("wifi_pass", pass);
    return prefs.getString("wifi_pass", "!") == pass &&
           prefs.putString("wifi_ssid", ssid) == ssid.length() &&
           prefs.putBool("wifi_on", true);
}

static void connectNetwork() {
    String pass = input ? lv_textarea_get_text(input) : "";
    clearPage();
    auto title = heading("Connecting...");
    control("Back", -56, Action::Scan);
    bool valid = !secured || (pass.length() >= 8 && pass.length() <= 64);
    if (valid) {
        WiFi.begin(ssid.c_str(), pass.c_str());
        uint32_t started = millis();
        while (action == Action::Wait && millis() - started < 18000) {
            tick();
            if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == ssid) break;
        }
    }
    if (action == Action::Wait && valid && WiFi.status() == WL_CONNECTED && WiFi.SSID() == ssid) {
        bool saved = saveNetwork(pass);
        clearPage();
        heading(saved ? "WiFi saved" : "Save failed");
        auto info = lv_label_create(screen);
        lv_label_set_text_fmt(info, "Connected\n%s", WiFi.localIP().toString().c_str());
        lv_obj_set_style_text_align(info, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(info);
        control("Restart", 0, Action::Restart);
        return;
    }
    WiFi.disconnect();
    lv_label_set_text(title, valid ? "Connection failed" : "Check password length");
    control("Retry", 56, Action::Select);
}

void run() {
    screen = lv_obj_create(nullptr);
    lv_scr_load(screen);
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);
    WiFi.disconnect();
    action = Action::Scan;
    for (;;) {
        switch (action) {
            case Action::Wait: tick(); break;
            case Action::Scan: scan(); break;
            case Action::Select: selectNetwork(); break;
            case Action::Connect: connectNetwork(); break;
            case Action::Restart: ESP.restart(); break;
        }
    }
}
}
#endif
