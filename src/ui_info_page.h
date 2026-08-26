#pragma once

#include <lvgl.h>

// Shared full-page overlay for read-only API data dumps (Settings category
// detail, Devices) reached from the Ultimate 64 tab: a title, a scrollable
// pre-allocated pool of plain-label rows, and a Back button. Only one such
// page is ever open at a time, so a single shared pool is reused rather than
// building a separate one per page.

// Called when the page's own Back button is tapped, after the page hides
// itself - e.g. return to a category list, or clear the status bar override.
typedef void (*ui_info_page_back_cb_t)();

// Pre-creates the (hidden) overlay and its row pool. Call once alongside the
// other *_build_pool() calls.
void ui_info_page_build_pool();

// Shows the overlay with the given title, clears all rows (call
// ui_info_page_add_row() afterwards to populate it), and sets what Back does.
void ui_info_page_show(const char *title, ui_info_page_back_cb_t on_back);

// Appends one row of text. Silently dropped if the pool is exhausted.
// `is_header` renders it larger, for category/section names.
void ui_info_page_add_row(const char *text, bool is_header = false);
