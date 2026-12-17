#ifndef NATIVE_TEST
#include "settings_pin.h"
#include <Arduino.h>
#include <Preferences.h>
#include <nvs.h>
#include <mbedtls/pkcs5.h>
#include <mbedtls/platform_util.h>

namespace SettingsPin {
namespace {
struct Record { uint8_t salt[16], hash[32]; };
enum class Mode { Unlock, Create, Repeat, Remove };
Mode mode;
Record pending;
char digits[7];
unsigned count, failures;
uint32_t blockedAt;
lv_obj_t *panel, *prompt, *mask, *edit, *removeBtn;
void (*accepted)();
void (*cancelled)();

bool derive(const uint8_t *salt, uint8_t *out) {
    mbedtls_md_context_t ctx;
    mbedtls_md_init(&ctx);
    bool ok = mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1) == 0 &&
        mbedtls_pkcs5_pbkdf2_hmac(&ctx, reinterpret_cast<unsigned char *>(digits),
                                  count, salt, 16, 10000, 32, out) == 0;
    mbedtls_md_free(&ctx);
    return ok;
}

// Missing key means first use. Never unlock on a read error.
enum class Status { Off, On, Error };
Status readRecord(Record &r) {
    nvs_handle_t handle;
    auto result = nvs_open("menu_lock", NVS_READONLY, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return Status::Off;
    if (result != ESP_OK) return Status::Error;
    size_t size = sizeof(r);
    result = nvs_get_blob(handle, "pin", &r, &size);
    nvs_close(handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return Status::Off;
    return result == ESP_OK && size == sizeof(r) ? Status::On : Status::Error;
}

void refresh(bool enabled) {
    lv_label_set_text(edit, enabled ? "Change PIN" : "Set PIN");
    if (enabled) lv_obj_clear_flag(removeBtn, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(removeBtn, LV_OBJ_FLAG_HIDDEN);
}

void clearInput() {
    mbedtls_platform_zeroize(digits, sizeof(digits));
    count = 0;
    lv_label_set_text(mask, "");
}

void finish(bool success) {
    clearInput();
    mbedtls_platform_zeroize(&pending, sizeof(pending));
    auto cb = success ? accepted : cancelled;
    lv_obj_del_async(panel);
    panel = nullptr;
    if (cb) cb();
}

void submit() {
    if (failures >= 5) {
        if (uint32_t(millis() - blockedAt) < 30000) {
            clearInput();
            lv_label_set_text(prompt, "Locked. Wait 30s");
            return;
        }
        failures = 0;
    }
    if (count < 4) {
        lv_label_set_text(prompt, "Enter 4-6 digits");
        return;
    }
    if (mode == Mode::Create) {
        esp_fill_random(pending.salt, sizeof(pending.salt));
        bool ok = derive(pending.salt, pending.hash);
        clearInput();
        if (ok) mode = Mode::Repeat;
        lv_label_set_text(prompt, ok ? "Repeat new PIN" : "PIN error");
        return;
    }
    Record r;
    if (mode == Mode::Repeat) r = pending;
    else if (readRecord(r) != Status::On) {
        clearInput();
        lv_label_set_text(prompt, "PIN read error");
        return;
    }
    uint8_t hash[32];
    bool ok = derive(r.salt, hash);
    clearInput();
    if (!ok) {
        lv_label_set_text(prompt, "PIN error");
        return;
    }
    uint8_t diff = 0;
    for (unsigned i = 0; i < sizeof(hash); ++i) diff |= hash[i] ^ r.hash[i];
    mbedtls_platform_zeroize(hash, sizeof(hash));
    if (diff) {
        if (mode == Mode::Repeat) {
            mode = Mode::Create;
            lv_label_set_text(prompt, "Mismatch. New PIN?");
        } else {
            if (++failures >= 5) blockedAt = millis();
            lv_label_set_text(prompt, failures >= 5 ? "Locked. Wait 30s" : "Incorrect PIN");
        }
        return;
    }
    failures = 0;
    if (mode != Mode::Unlock) {
        Preferences prefs;
        bool enable = mode == Mode::Repeat;
        if (!prefs.begin("menu_lock", false) ||
            !(enable ? prefs.putBytes("pin", &pending, sizeof(pending)) == sizeof(pending)
                     : prefs.remove("pin"))) {
            lv_label_set_text(prompt, "PIN save failed");
            return;
        }
        refresh(enable);
    }
    finish(true);
}

void key(lv_event_t *e) {
    auto keys = lv_event_get_target(e);
    auto id = lv_btnmatrix_get_selected_btn(keys);
    if (!panel || id == LV_BTNMATRIX_BTN_NONE) return;
    const char *s = lv_btnmatrix_get_btn_text(keys, id);
    if (!s) return;
    if (*s == 'X') return finish(false);
    if (*s == 'O') return submit();
    if (*s == 'D') {
        if (count) digits[--count] = 0;
    } else if (*s >= '0' && *s <= '9' && count < 6) digits[count++] = *s;
    lv_label_set_text(mask, "******" + (6 - count));
}

void open(Mode next, void (*yes)() = nullptr, void (*no)() = nullptr) {
    if (panel) return;
    mode = next;
    accepted = yes;
    cancelled = no;
    panel = lv_obj_create(lv_layer_top());
    lv_obj_set_size(panel, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_pad_all(panel, 4, 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    prompt = lv_label_create(panel);
    lv_label_set_text(prompt, mode == Mode::Create ? "New PIN (4-6 digits)" :
                              mode == Mode::Remove ? "PIN to remove lock" : "Settings PIN");
    lv_obj_align(prompt, LV_ALIGN_TOP_MID, 0, 0);
    mask = lv_label_create(panel);
    clearInput();
    lv_obj_align(mask, LV_ALIGN_TOP_MID, 0, 21);
    static const char *map[] = {"1","2","3","X","\n","4","5","6","Del","\n",
                                "7","8","9","0","\n","OK",""};
    auto keys = lv_btnmatrix_create(panel);
    lv_btnmatrix_set_map(keys, map);
    lv_btnmatrix_set_btn_ctrl_all(keys, LV_BTNMATRIX_CTRL_NO_REPEAT);
    lv_btnmatrix_set_btn_ctrl_all(keys, LV_BTNMATRIX_CTRL_CLICK_TRIG);
    lv_obj_set_style_pad_all(keys, 3, 0);
    lv_obj_set_style_pad_gap(keys, 4, 0);
    lv_obj_set_size(keys, LV_PCT(100), lv_disp_get_ver_res(nullptr) - 56);
    lv_obj_align(keys, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_event_cb(keys, key, LV_EVENT_VALUE_CHANGED, nullptr);
    if (lv_indev_get_act()) lv_indev_wait_release(lv_indev_get_act());
}
}

bool visible() { return panel != nullptr; }

bool enabled() {
    Record r;
    return readRecord(r) != Status::Off;
}

void request(void (*allow)(), void (*cancel)()) {
    Record r;
    if (readRecord(r) == Status::Off) allow();
    else open(Mode::Unlock, allow, cancel);
}

void addControls(lv_obj_t *list) {
    auto change = lv_btn_create(list);
    edit = lv_label_create(change);
    lv_obj_add_event_cb(change, [](lv_event_t *) { open(Mode::Create); }, LV_EVENT_CLICKED, nullptr);
    removeBtn = lv_btn_create(list);
    lv_label_set_text(lv_label_create(removeBtn), "Remove PIN");
    lv_obj_add_event_cb(removeBtn, [](lv_event_t *) { open(Mode::Remove); }, LV_EVENT_CLICKED, nullptr);
    Record r;
    refresh(readRecord(r) != Status::Off);
}
}
#endif
