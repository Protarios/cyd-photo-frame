#pragma once
#ifndef NATIVE_TEST
#include <lvgl.h>
bool takeSdSetupRequest();
void addSdSetupButton(lv_obj_t *parent);
void runSdSetup();
#endif
