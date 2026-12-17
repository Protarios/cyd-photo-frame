#pragma once
#ifndef NATIVE_TEST
#include <lvgl.h>
namespace SettingsPin {
bool enabled();
bool visible();
void request(void (*allow)(), void (*cancel)());
void addControls(lv_obj_t *list);
}
#endif
