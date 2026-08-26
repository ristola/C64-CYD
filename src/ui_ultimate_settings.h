#pragma once

#include <lvgl.h>

// Settings page reached from the Ultimate 64 tab: a scrollable list of
// buttons, one per /v1/configs category (Wi-Fi settings, Tape Settings,
// etc.). Tapping one drills into ui_info_page showing that category's items,
// whose Back button returns here rather than closing out entirely.
//
// Separately, opening this page also kicks off a background pass (one
// category per timer tick, not blocking the interactive list) that fetches
// every category's items and writes them to /ultimate_settings.txt on the
// SD card once complete.

// Pre-creates the (hidden) overlay and its category-button pool. Call once
// alongside the other *_build_pool() calls, after ui_info_page_build_pool()
// since a category tap shows that page.
void ui_ultimate_settings_build_pool();

// Shows the category list, sets the status bar override, and (re)fetches
// the category names plus starts the background SD-dump pass.
void ui_ultimate_settings_show();
