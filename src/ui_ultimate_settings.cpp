#include "ui_ultimate_settings.h"

#include <SD.h>
#include <vector>

#include "app_state.h"
#include "ui_info_page.h"
#include "ui_shell.h"
#include "ultimate_api.h"

namespace
{
    // /v1/configs currently lists 17 categories - headroom for growth.
    constexpr int kMaxCategories = 24;

    // 64px button + 8px row gap between items.
    constexpr int32_t kRowHeightPx = 64 + 8;
    constexpr int32_t kPageScrollPx = 5 * kRowHeightPx;
    constexpr int32_t kSliderMax = 1000;

    lv_obj_t *s_overlay = nullptr;
    lv_obj_t *s_list_container = nullptr;
    lv_obj_t *s_scroll_slider = nullptr;
    lv_obj_t *s_category_btns[kMaxCategories];
    std::vector<String> s_categories;
    bool s_syncing_slider = false;

    int32_t list_max_scroll_y()
    {
        return lv_obj_get_scroll_y(s_list_container) + lv_obj_get_scroll_bottom(s_list_container);
    }

    void on_page_up_clicked(lv_event_t *)
    {
        lv_obj_scroll_to_y(s_list_container, lv_obj_get_scroll_y(s_list_container) - kPageScrollPx, LV_ANIM_ON);
    }

    void on_page_down_clicked(lv_event_t *)
    {
        lv_obj_scroll_to_y(s_list_container, lv_obj_get_scroll_y(s_list_container) + kPageScrollPx, LV_ANIM_ON);
    }

    // Keeps the slider's thumb reflecting the list's position regardless of
    // how it got there - swipe, the page buttons, or the slider itself.
    //
    // LVGL's vertical bar/slider renders min_value at the BOTTOM of the
    // track and max_value at the TOP (confirmed in lv_bar.c's draw_indic:
    // the indicator grows upward from the bottom as value increases). We
    // want the opposite feel - top of slider = top of list (item 1), bottom
    // of slider = bottom of list - so the value is inverted (kSliderMax -
    // ...) on both ends of the sync.
    void on_list_scrolled(lv_event_t *)
    {
        if (s_syncing_slider)
            return;
        int32_t max_scroll = list_max_scroll_y();
        int32_t value = max_scroll > 0
                             ? kSliderMax - static_cast<int32_t>((static_cast<int64_t>(lv_obj_get_scroll_y(s_list_container)) * kSliderMax) / max_scroll)
                             : kSliderMax;
        s_syncing_slider = true;
        lv_slider_set_value(s_scroll_slider, value, LV_ANIM_OFF);
        s_syncing_slider = false;
    }

    void apply_slider_value_to_scroll()
    {
        int32_t max_scroll = list_max_scroll_y();
        int32_t inverted_value = kSliderMax - lv_slider_get_value(s_scroll_slider);
        int32_t target = static_cast<int32_t>((static_cast<int64_t>(inverted_value) * max_scroll) / kSliderMax);
        s_syncing_slider = true;
        lv_obj_scroll_to_y(s_list_container, target, LV_ANIM_OFF);
        s_syncing_slider = false;
    }

    void on_slider_changed(lv_event_t *)
    {
        if (s_syncing_slider)
            return;
        apply_slider_value_to_scroll();
    }

    // LVGL's own slider only starts following the finger once it has moved
    // past a small internal threshold (to tell a drag from a tap), and a
    // tap-without-drag only takes effect on release. That reads as
    // unresponsive - jump and track the touch immediately on first contact
    // and every move instead, computed directly from the raw touch point.
    void on_slider_touch(lv_event_t *)
    {
        if (s_syncing_slider)
            return;

        lv_indev_t *indev = lv_indev_active();
        if (indev == nullptr)
            return;
        lv_point_t p;
        lv_indev_get_point(indev, &p);

        lv_area_t coords;
        lv_obj_get_coords(s_scroll_slider, &coords);
        int32_t pad_top = lv_obj_get_style_pad_top(s_scroll_slider, LV_PART_MAIN);
        int32_t pad_bottom = lv_obj_get_style_pad_bottom(s_scroll_slider, LV_PART_MAIN);
        int32_t track_h = (coords.y2 - coords.y1) - pad_top - pad_bottom;
        if (track_h <= 0)
            return;

        int32_t rel_y = p.y - (coords.y1 + pad_top);
        if (rel_y < 0)
            rel_y = 0;
        if (rel_y > track_h)
            rel_y = track_h;

        // Same top=max/bottom=min inversion as everywhere else in this file.
        int32_t value = kSliderMax - static_cast<int32_t>((static_cast<int64_t>(rel_y) * kSliderMax) / track_h);
        lv_slider_set_value(s_scroll_slider, value, LV_ANIM_OFF);
        apply_slider_value_to_scroll();
    }

    // Background pass: fetches every category's items (not just the one the
    // user taps into) so a full dump can be written to SD, without blocking
    // the interactive button list - one category per tick, same reasoning
    // as the rest of this app's async API-polling timers.
    size_t s_dump_index = 0;
    lv_timer_t *s_dump_timer = nullptr;
    String s_dump_buffer;

    void save_dump_to_sd()
    {
        if (!g_sd_ready)
            return;
        File f = SD.open("/ultimate_settings.txt", FILE_WRITE);
        if (!f)
            return;
        f.print(s_dump_buffer);
        f.close();
    }

    void poll_background_dump(lv_timer_t *)
    {
        if (s_dump_index >= s_categories.size())
        {
            lv_timer_delete(s_dump_timer);
            s_dump_timer = nullptr;
            save_dump_to_sd();
            return;
        }

        const String &category = s_categories[s_dump_index++];
        s_dump_buffer += category + "\n";

        std::vector<ConfigItem> items;
        if (ultimate_get_config_items(g_config, category, items))
        {
            for (auto &item : items)
                s_dump_buffer += "  " + item.key + ": " + item.value + "\n";
        }
    }

    void on_back_to_ultimate64(lv_event_t *)
    {
        ui_shell_clear_status_override();
        lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    // Also used as ui_info_page's back-callback when returning from a
    // category's detail view.
    void show_category_list()
    {
        lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    void on_category_clicked(lv_event_t *e)
    {
        int index = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
        if (index < 0 || index >= static_cast<int>(s_categories.size()))
            return;
        const String &category = s_categories[index];

        lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
        ui_info_page_show(category.c_str(), show_category_list);

        std::vector<ConfigItem> items;
        if (ultimate_get_config_items(g_config, category, items) && !items.empty())
        {
            for (auto &item : items)
                ui_info_page_add_row((item.key + ": " + item.value).c_str());
        }
        else
        {
            ui_info_page_add_row("(unavailable)");
        }
    }
}

void ui_ultimate_settings_build_pool()
{
    s_overlay = lv_obj_create(lv_layer_top());
    lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(s_overlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_overlay, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(s_overlay, 16, 0);
    lv_obj_set_flex_flow(s_overlay, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_overlay, 8, 0);
    lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_SCROLLABLE);

    // Manual alignment, not a flex row with space-between: the title needs
    // to sit dead-center regardless of the (left-aligned) Back button's
    // width, which space-between can't do for an off-center child.
    lv_obj_t *header_row = lv_obj_create(s_overlay);
    lv_obj_remove_style_all(header_row);
    lv_obj_set_width(header_row, LV_PCT(100));
    lv_obj_set_height(header_row, 56);
    lv_obj_clear_flag(header_row, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *back_btn = lv_button_create(header_row);
    lv_obj_set_size(back_btn, 100, 56);
    lv_obj_align(back_btn, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *back_lbl = lv_label_create(back_btn);
    lv_label_set_text(back_lbl, "Back");
    lv_obj_set_style_text_font(back_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(back_lbl);
    lv_obj_add_event_cb(back_btn, on_back_to_ultimate64, LV_EVENT_CLICKED, nullptr);

    lv_obj_t *title = lv_label_create(header_row);
    lv_label_set_text(title, "Settings");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, 0);

    lv_obj_t *body_row = lv_obj_create(s_overlay);
    lv_obj_remove_style_all(body_row);
    lv_obj_set_width(body_row, LV_PCT(100));
    lv_obj_set_flex_grow(body_row, 1);
    lv_obj_set_flex_flow(body_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(body_row, 10, 0);
    lv_obj_clear_flag(body_row, LV_OBJ_FLAG_SCROLLABLE);

    // Left: page-up/page-down (5 rows each), big enough for an easy tap.
    lv_obj_t *page_col = lv_obj_create(body_row);
    lv_obj_remove_style_all(page_col);
    lv_obj_set_size(page_col, 90, LV_PCT(100));
    lv_obj_set_flex_flow(page_col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(page_col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(page_col, 10, 0);
    lv_obj_clear_flag(page_col, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *page_up_btn = lv_button_create(page_col);
    lv_obj_set_size(page_up_btn, 90, 140);
    lv_obj_t *page_up_lbl = lv_label_create(page_up_btn);
    lv_label_set_text(page_up_lbl, LV_SYMBOL_UP);
    lv_obj_set_style_text_font(page_up_lbl, &lv_font_montserrat_28, 0);
    lv_obj_center(page_up_lbl);
    lv_obj_add_event_cb(page_up_btn, on_page_up_clicked, LV_EVENT_CLICKED, nullptr);

    lv_obj_t *page_down_btn = lv_button_create(page_col);
    lv_obj_set_size(page_down_btn, 90, 140);
    lv_obj_t *page_down_lbl = lv_label_create(page_down_btn);
    lv_label_set_text(page_down_lbl, LV_SYMBOL_DOWN);
    lv_obj_set_style_text_font(page_down_lbl, &lv_font_montserrat_28, 0);
    lv_obj_center(page_down_lbl);
    lv_obj_add_event_cb(page_down_btn, on_page_down_clicked, LV_EVENT_CLICKED, nullptr);

    s_list_container = lv_obj_create(body_row);
    lv_obj_remove_style_all(s_list_container);
    lv_obj_set_flex_grow(s_list_container, 1);
    lv_obj_set_height(s_list_container, LV_PCT(100));
    lv_obj_set_flex_flow(s_list_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_list_container, 8, 0);
    // Left padding matches the slack the 92%-width buttons already leave on
    // the right (before the slider column), so the gap on both sides of the
    // button list is the same.
    lv_obj_set_style_pad_left(s_list_container, 48, 0);
    lv_obj_add_event_cb(s_list_container, on_list_scrolled, LV_EVENT_SCROLL, nullptr);

    // Right: a thin, empty (no filled progress bar) track with a small pill
    // thumb - a page-position indicator, not a volume-style slider. Two
    // objects stacked: a purely decorative thin outlined line for the track
    // look, and the actual lv_slider on top of it sized to the full column
    // width so there's still a generous area to grab and drag, with its own
    // background/indicator made invisible so only its knob shows.
    lv_obj_t *slider_wrap = lv_obj_create(body_row);
    lv_obj_remove_style_all(slider_wrap);
    lv_obj_set_size(slider_wrap, 56, LV_PCT(100));
    lv_obj_clear_flag(slider_wrap, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *track_line = lv_obj_create(slider_wrap);
    lv_obj_remove_style_all(track_line);
    lv_obj_set_size(track_line, 6, LV_PCT(100));
    lv_obj_align(track_line, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(track_line, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(track_line, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(track_line, 1, 0);
    lv_obj_set_style_border_color(track_line, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_set_style_border_opa(track_line, LV_OPA_50, 0);
    lv_obj_set_style_radius(track_line, 3, 0);
    lv_obj_clear_flag(track_line, LV_OBJ_FLAG_CLICKABLE);

    s_scroll_slider = lv_slider_create(slider_wrap);
    lv_obj_set_size(s_scroll_slider, 56, LV_PCT(100));
    lv_obj_align(s_scroll_slider, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_opa(s_scroll_slider, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(s_scroll_slider, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_scroll_slider, LV_OPA_TRANSP, LV_PART_INDICATOR);
    // A vertical slider's knob size comes from the object's own width (56)
    // plus LV_PART_KNOB padding - width/height styles on the knob part are
    // ignored by lv_slider's own drawing code, confirmed by reading
    // lv_slider.c's position_knob(). A true circle (no knob padding) means
    // its base size is 56x56, so half its height (28, +2 margin) is how
    // much the value range needs to be inset via MAIN's top/bottom padding
    // to keep it from extending past the slider's own bounds and getting
    // clipped in half at the extremes.
    lv_obj_set_style_pad_top(s_scroll_slider, 30, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(s_scroll_slider, 30, LV_PART_MAIN);
    lv_obj_set_style_radius(s_scroll_slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_bg_color(s_scroll_slider, lv_palette_main(LV_PALETTE_GREY), LV_PART_KNOB);
    lv_obj_set_style_bg_opa(s_scroll_slider, LV_OPA_COVER, LV_PART_KNOB);
    lv_slider_set_range(s_scroll_slider, 0, kSliderMax);
    lv_obj_add_event_cb(s_scroll_slider, on_slider_changed, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_add_event_cb(s_scroll_slider, on_slider_touch, LV_EVENT_PRESSED, nullptr);
    lv_obj_add_event_cb(s_scroll_slider, on_slider_touch, LV_EVENT_PRESSING, nullptr);
    // LVGL's own slider has an internal RELEASED handler that recomputes
    // the value using its default (non-inverted) mapping, running before
    // this callback - without also handling release ourselves, that
    // internal recompute wins and the knob visibly jumps the instant you
    // let go. Re-applying our own (inverted) calculation here overrides it.
    lv_obj_add_event_cb(s_scroll_slider, on_slider_touch, LV_EVENT_RELEASED, nullptr);
    lv_obj_add_event_cb(s_scroll_slider, on_slider_touch, LV_EVENT_PRESS_LOST, nullptr);

    for (int i = 0; i < kMaxCategories; i++)
    {
        lv_obj_t *btn = lv_button_create(s_list_container);
        // Narrower than the container (left-aligned by default), leaving a
        // dead-zone buffer before the slider column so dragging it doesn't
        // also catch a button's edge.
        lv_obj_set_width(btn, LV_PCT(92));
        lv_obj_set_height(btn, 64);
        lv_obj_add_flag(btn, LV_OBJ_FLAG_HIDDEN);

        lv_obj_t *lbl = lv_label_create(btn);
        lv_label_set_text(lbl, "");
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_24, 0);
        lv_obj_center(lbl);

        lv_obj_add_event_cb(btn, on_category_clicked, LV_EVENT_CLICKED,
                             reinterpret_cast<void *>(static_cast<intptr_t>(i)));
        s_category_btns[i] = btn;
    }
}

void ui_ultimate_settings_show()
{
    ui_shell_set_status_override("Ultimate 64 - Settings");
    show_category_list();

    // Reset to the top and put the knob at the corresponding (top) end of
    // its track, rather than relying on a scroll event to correct it later.
    lv_obj_scroll_to_y(s_list_container, 0, LV_ANIM_OFF);
    lv_slider_set_value(s_scroll_slider, kSliderMax, LV_ANIM_OFF);

    for (int i = 0; i < kMaxCategories; i++)
        lv_obj_add_flag(s_category_btns[i], LV_OBJ_FLAG_HIDDEN);

    s_categories.clear();
    if (!ultimate_get_config_categories(g_config, s_categories))
        return;

    int n = static_cast<int>(s_categories.size());
    if (n > kMaxCategories)
        n = kMaxCategories;
    for (int i = 0; i < n; i++)
    {
        lv_obj_t *lbl = lv_obj_get_child(s_category_btns[i], 0);
        lv_label_set_text(lbl, s_categories[i].c_str());
        lv_obj_clear_flag(s_category_btns[i], LV_OBJ_FLAG_HIDDEN);
    }

    s_dump_buffer = "";
    s_dump_index = 0;
    if (s_dump_timer != nullptr)
        lv_timer_delete(s_dump_timer);
    s_dump_timer = lv_timer_create(poll_background_dump, 30, nullptr);
}
