#include "ui_info_page.h"

namespace
{
    // Generous headroom for the largest expected dump (one Settings category
    // can have a dozen-plus items; Devices has one header + a few lines per
    // drive).
    constexpr int kMaxRows = 60;

    lv_obj_t *s_overlay = nullptr;
    lv_obj_t *s_title = nullptr;
    lv_obj_t *s_rows_container = nullptr;
    lv_obj_t *s_rows[kMaxRows];
    int s_next_row = 0;
    ui_info_page_back_cb_t s_on_back = nullptr;

    void on_back_clicked(lv_event_t *)
    {
        lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
        if (s_on_back != nullptr)
            s_on_back();
    }
}

void ui_info_page_build_pool()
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

    // Manual alignment, not a flex row with space-between - same reasoning
    // as ui_ultimate_settings.cpp's header: the title needs to sit
    // dead-center regardless of the (left-aligned) Back button's width.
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
    lv_obj_add_event_cb(back_btn, on_back_clicked, LV_EVENT_CLICKED, nullptr);

    s_title = lv_label_create(header_row);
    lv_label_set_text(s_title, "");
    lv_obj_set_style_text_color(s_title, lv_color_white(), 0);
    lv_obj_set_style_text_font(s_title, &lv_font_montserrat_28, 0);
    lv_obj_align(s_title, LV_ALIGN_CENTER, 0, 0);

    s_rows_container = lv_obj_create(s_overlay);
    lv_obj_remove_style_all(s_rows_container);
    lv_obj_set_width(s_rows_container, LV_PCT(100));
    lv_obj_set_flex_grow(s_rows_container, 1);
    lv_obj_set_flex_flow(s_rows_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_rows_container, 4, 0);

    for (int i = 0; i < kMaxRows; i++)
    {
        lv_obj_t *row = lv_label_create(s_rows_container);
        lv_obj_set_width(row, LV_PCT(100));
        lv_label_set_text(row, "");
        lv_obj_set_style_text_color(row, lv_color_white(), 0);
        lv_obj_add_flag(row, LV_OBJ_FLAG_HIDDEN);
        s_rows[i] = row;
    }
}

void ui_info_page_show(const char *title, ui_info_page_back_cb_t on_back)
{
    s_on_back = on_back;
    lv_label_set_text(s_title, title);
    for (int i = 0; i < kMaxRows; i++)
        lv_obj_add_flag(s_rows[i], LV_OBJ_FLAG_HIDDEN);
    s_next_row = 0;
    lv_obj_scroll_to_y(s_rows_container, 0, LV_ANIM_OFF);
    lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
}

void ui_info_page_add_row(const char *text, bool is_header)
{
    if (s_next_row >= kMaxRows)
        return;

    lv_obj_t *row = s_rows[s_next_row++];
    lv_label_set_text(row, text);
    lv_obj_set_style_text_font(row, is_header ? &lv_font_montserrat_28 : &lv_font_montserrat_24, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_HIDDEN);
}
