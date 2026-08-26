#pragma once

#include <lvgl.h>

// Setup page reached from the hamburger drawer: a CallSign field + Details
// button that looks up FCC amateur radio license info (name, address,
// license class, dates, FRN) via callook.info.

void ui_setup_build_pool();
void ui_setup_show();
