#pragma once

#include <lvgl.h>

// Top status bar (hamburger menu icon) sitting above the tabview, plus the
// drawer menu it opens (Wi-Fi, Ultimate Host, Machine Control), replacing
// the quick-action button row that used to live on Home. The drawer and the
// screens it opens are full-screen overlays on lv_layer_top(), so the
// tabview underneath is never torn down/rebuilt when navigating away from
// it - see ui_wifi_setup.h, ui_ultimate_setup.h, ui_machine_control.h.

// Builds the top bar as a child of `parent` (the root screen). Create this
// before the tabview, which should be `parent`'s other child, sized to fill
// the remaining space below this bar.
void ui_shell_create(lv_obj_t *parent);

// Pre-creates the (hidden) drawer overlay. Call once after the first
// successful render, alongside the other *_build_pool() calls (and after
// the drawer destinations' own build_pool() calls, since opening one of them
// is wired up here).
void ui_shell_build_pool();

// Replaces the centered status text with a fixed string (e.g. while a
// full-page overlay like Settings/Devices is open) and pauses the periodic
// Ultimate-status refresh that would otherwise overwrite it.
void ui_shell_set_status_override(const char *text);

// Restores the periodic Ultimate product/IP/firmware status text.
void ui_shell_clear_status_override();

// Call whenever the tabview's active tab changes. While Home is active, the
// status bar shows a plain "C64 Ultimate" instead of the live product/IP/fw
// status (Home already shows Wi-Fi status itself, so the top bar doesn't
// need to repeat similar info there) - lower priority than a status
// override, which still wins regardless of which tab is active.
void ui_shell_notify_tab_changed(bool is_home_tab);
