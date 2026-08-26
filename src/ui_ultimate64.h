#pragma once

#include <lvgl.h>

// Builds the Ultimate 64 tab: a grid of icon buttons (Reset/Menu/Pause/
// Resume/Power Off) that call the Ultimate's machine-control API directly.
// Power Off pops up a confirm/cancel dialog first rather than firing
// immediately.
void ui_ultimate64_create(lv_obj_t *parent);
