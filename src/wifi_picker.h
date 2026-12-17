#pragma once
#ifndef NATIVE_TEST
#include <lvgl.h>
namespace WifiPicker {
bool requested();
void run();
lv_obj_t *button(lv_obj_t *parent, bool portal);
}
#endif
