#ifndef NATIVE_TEST
#include "albums.h"
#include "app_state.h"
#include "lvgl_manager.h"
#include "touch_manager.h"
#include <lvgl.h>

namespace Albums {
static lv_obj_t *picker, *previous, *roller;
static std::vector<std::string> choices;
static bool done, released;

void openPicker() {
    previous = lv_scr_act();
    picker = lv_obj_create(nullptr);
    done = released = false;
    choices = list();
    choices.insert(choices.begin(), "");
    std::string options = "All photos";
    unsigned index = 0;
    for (unsigned i = 1; i < choices.size(); ++i) {
        options += "\n" + choices[i];
        if (choices[i] == active) index = i;
    }
    auto title = lv_label_create(picker);
    lv_label_set_text(title, "Choose album");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 8);

    roller = lv_roller_create(picker);
    lv_obj_set_width(roller, LV_PCT(96));
    lv_obj_set_style_text_line_space(roller, 14, 0);
    lv_roller_set_options(roller, options.c_str(), LV_ROLLER_MODE_NORMAL);
    lv_roller_set_visible_row_count(roller, 5);
    lv_roller_set_selected(roller, index, LV_ANIM_OFF);
    lv_obj_align(roller, LV_ALIGN_CENTER, 0, -10);

    for (int play = 0; play <= 1; ++play) {
        auto button = lv_btn_create(picker);
        lv_obj_set_size(button, 106, 38);
        lv_obj_align(button, LV_ALIGN_BOTTOM_MID, play ? 56 : -56, -6);
        auto label = lv_label_create(button);
        lv_label_set_text(label, play ? "Play" : "Back");
        lv_obj_center(label);
        lv_obj_add_event_cb(button, [](lv_event_t *event) {
            selected = lv_event_get_user_data(event) ? choices[lv_roller_get_selected(roller)] : active;
            done = true;
        }, LV_EVENT_CLICKED, play ? roller : nullptr);
    }
    lv_scr_load(picker);
    lv_refr_now(nullptr);
}

bool pickerFinished() {
    // The opening gesture must not scroll the list or press a button.
    if (!released) released = !TouchManager::isTouched();
    if (released) LVGLManager::handle();
    if (!done) return false;
    lv_scr_load(previous);
    lv_obj_del(picker);
    choices.clear();
    return true;
}
}
#endif
