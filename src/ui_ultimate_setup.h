#pragma once

#include <lvgl.h>

// Ultimate Host setup screen, reached from the hamburger drawer menu. A
// full-screen overlay on lv_layer_top(), like the other drawer destinations
// - see ui_shell.h. IP/hostname field paired with LVGL's built-in numeric
// keyboard (digits + "." + backspace), per the "only numeric and . buttons"
// request - easier to enter an IP address correctly on a touchscreen than
// hunting across a full QWERTY layout.

// Pre-creates the (hidden) overlay content. Call once after the first
// successful render, alongside the other *_build_pool() calls.
void ui_ultimate_setup_build_pool();

// Shows the overlay, pre-filled with the currently-configured host.
void ui_ultimate_setup_show();
