#pragma once

#include <lvgl.h>

// Builds the microSD file browser tab's static content inside `parent` (top
// bar, empty list container, status label). Call ui_files_build_pool() once
// the first frame has rendered, then ui_files_start() to load the initial
// directory listing.
void ui_files_create(lv_obj_t *parent);

// Pre-creates the (initially hidden) pools of row/action widgets. Must be
// called after the first successful render - see notes in ui_files.cpp.
void ui_files_build_pool();

// Loads the initial directory listing. Call after ui_files_build_pool().
void ui_files_start();
