#ifndef NATIVE_TEST
#include "sd_setup.h"
#include "settings_pin.h"
#include <Arduino.h>
#include <SD.h>
#include <sd_diskio.h>
#include <ff.h>
#include "lvgl_manager.h"

// Retain only the request to open the menu across a software reset.
// No destructive operation is ever queued or replayed on boot.
static RTC_NOINIT_ATTR uint32_t menuRequest;
static constexpr uint32_t menuKey = 0x53444D31;

bool takeSdSetupRequest() {
    bool requested = esp_reset_reason() == ESP_RST_SW && menuRequest == menuKey;
    menuRequest = 0;
    return requested;
}

void addSdSetupButton(lv_obj_t *parent) {
    auto button = lv_btn_create(parent);
    lv_obj_set_size(button, 194, 36);
    lv_label_set_text(lv_label_create(button), "SD setup (restart)");
    lv_obj_center(lv_obj_get_child(button, 0));
    lv_obj_add_event_cb(button, [](lv_event_t *) {
        SettingsPin::request([]() {
            menuRequest = menuKey;
            ESP.restart();
        }, nullptr);
    }, LV_EVENT_CLICKED, nullptr);
}

static const char *prepareCard(bool format) {
    constexpr int hz = 10000000;
    if (format) {
        // Arduino-ESP32 2.0.17 registers the SD disk separately from VFS.
        // Only use the drive assigned to this card, never a fixed drive number.
        uint8_t id = sdcard_init(SD_CS_PIN, &SPI, hz);
        if (id >= FF_VOLUMES) return "SD unavailable";
        char path[] = {char('0' + id), ':', 0};
        static BYTE buffer[FF_MAX_SS];
        auto result = f_mkfs(path, FM_FAT32, 0, buffer, sizeof(buffer));
        sdcard_uninit(id);
        if (result != FR_OK) {
            Serial.printf("[SD] f_mkfs error %d\n", int(result));
            return "Format failed. Check card.";
        }
    }
    if (!SD.begin(SD_CS_PIN, SPI, hz, "/sd", 10, false))
        return "Cannot mount SD card.";
    if (!SD.exists("/cache")) SD.mkdir("/cache");
    File dir = SD.open("/cache");
    bool ready = dir && dir.isDirectory();
    dir.close();
    SD.end();
    if (!ready) return "Cannot open /cache.";
    return format ? "FAT32 ready. /cache OK." : "SD ready. /cache OK.";
}

enum class Choice { None, Init, Format, Erase, Back, Restart };
static Choice choice;

static constexpr bool mayFormat(bool confirming, Choice action) {
    return confirming && action == Choice::Erase;
}
static_assert(!mayFormat(false, Choice::Erase), "Require confirmation screen");
static_assert(!mayFormat(false, Choice::Format), "First tap only opens confirmation");
static_assert(!mayFormat(true, Choice::Back), "Cancel must preserve data");
static_assert(!mayFormat(false, Choice::Init), "Initialize must preserve data");
static_assert(mayFormat(true, Choice::Erase), "Explicit confirmation enables format");

static void option(lv_obj_t *screen, int y, const char *text, Choice action) {
    auto btn = lv_btn_create(screen);
    lv_obj_set_size(btn, 196, 36);
    lv_obj_align(btn, LV_ALIGN_TOP_MID, 0, y);
    if (action == Choice::Erase)
        lv_obj_set_style_bg_color(btn, lv_color_hex(0xB82038), 0);
    auto label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    lv_obj_add_event_cb(btn, [](lv_event_t *e) {
        if (choice == Choice::None)
            choice = static_cast<Choice>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
    }, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<uintptr_t>(action)));
}

void runSdSetup() {
    auto screen = lv_obj_create(nullptr);
    lv_scr_load(screen);
    const char *result = nullptr;
    bool confirm = false;
    for (;;) {
        lv_obj_clean(screen);
        auto info = lv_label_create(screen);
        lv_obj_set_width(info, LV_PCT(96));
        lv_obj_set_style_text_align(info, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(info, LV_ALIGN_TOP_MID, 0, 8);
        if (result) {
            lv_label_set_text(info, result);
            option(screen, 90, "Restart", Choice::Restart);
        } else if (confirm) {
            lv_label_set_text(info, "Format SD as FAT32?\nALL files will be lost!");
            option(screen, 75, "Cancel", Choice::Back);
            option(screen, 176, "Erase entire SD", Choice::Erase);
        } else {
            lv_label_set_text(info, "SD setup\nInitialize keeps files.");
            option(screen, 65, "Initialize /cache", Choice::Init);
            option(screen, 110, "Format FAT32...", Choice::Format);
            option(screen, 155, "Restart", Choice::Restart);
        }
        choice = Choice::None;
        while (choice == Choice::None) {
            LVGLManager::handle();
            delay(10);
        }
        if (choice == Choice::Restart) ESP.restart();
        const bool erase = mayFormat(confirm, choice);
        if (choice == Choice::Init || erase) {
            lv_obj_clean(screen);
            auto status = lv_label_create(screen);
            lv_label_set_text(status, "Working... Keep power on.");
            lv_obj_center(status);
            lv_refr_now(nullptr);
            result = prepareCard(erase);
        }
        confirm = choice == Choice::Format;
    }
}
#endif
