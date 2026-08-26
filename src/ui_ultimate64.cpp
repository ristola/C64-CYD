#include "ui_ultimate64.h"

#include "app_state.h"
#include "ui_ultimate_settings.h"
#include "ultimate_api.h"

namespace
{
    lv_obj_t *s_power_confirm = nullptr;

    void on_action_clicked(lv_event_t *e)
    {
        const char *action = static_cast<const char *>(lv_event_get_user_data(e));
        ultimate_machine_action(g_config, action);
    }

    void on_power_icon_clicked(lv_event_t *)
    {
        lv_obj_clear_flag(s_power_confirm, LV_OBJ_FLAG_HIDDEN);
    }

    void on_settings_icon_clicked(lv_event_t *)
    {
        ui_ultimate_settings_show();
    }

    void on_power_off_confirmed(lv_event_t *)
    {
        ultimate_machine_action(g_config, "poweroff");
        lv_obj_add_flag(s_power_confirm, LV_OBJ_FLAG_HIDDEN);
    }

    void on_power_cancel_clicked(lv_event_t *)
    {
        lv_obj_add_flag(s_power_confirm, LV_OBJ_FLAG_HIDDEN);
    }

    // Colorful rounded-square icon + caption below it, app-launcher style.
    void make_icon_tile(lv_obj_t *parent, const char *symbol, const char *caption,
                         lv_event_cb_t cb, void *user_data, lv_color_t color)
    {
        lv_obj_t *tile = lv_obj_create(parent);
        lv_obj_remove_style_all(tile);
        lv_obj_set_size(tile, 96, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(tile, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(tile, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(tile, 6, 0);
        lv_obj_clear_flag(tile, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *icon_btn = lv_button_create(tile);
        lv_obj_set_size(icon_btn, 88, 88);
        lv_obj_set_style_radius(icon_btn, 20, 0);
        lv_obj_set_style_bg_color(icon_btn, color, 0);
        lv_obj_set_style_bg_opa(icon_btn, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(icon_btn, lv_color_darken(color, LV_OPA_30), LV_STATE_PRESSED);
        lv_obj_set_style_shadow_opa(icon_btn, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(icon_btn, 0, 0);
        lv_obj_add_event_cb(icon_btn, cb, LV_EVENT_CLICKED, user_data);

        lv_obj_t *icon_lbl = lv_label_create(icon_btn);
        lv_label_set_text(icon_lbl, symbol);
        lv_obj_set_style_text_color(icon_lbl, lv_color_white(), 0);
        lv_obj_set_style_text_font(icon_lbl, &lv_font_montserrat_28, 0);
        lv_obj_center(icon_lbl);

        lv_obj_t *caption_lbl = lv_label_create(tile);
        lv_label_set_text(caption_lbl, caption);
        // No explicit color - the tab body uses the default light theme
        // (never overridden to dark), so default/black text is what's
        // actually visible here; white text was invisible against it.
        lv_obj_set_style_text_font(caption_lbl, &lv_font_montserrat_14, 0);
    }

    lv_obj_t *make_grid_row(lv_obj_t *parent)
    {
        lv_obj_t *row = lv_obj_create(parent);
        lv_obj_remove_style_all(row);
        lv_obj_set_width(row, LV_PCT(100));
        lv_obj_set_height(row, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        return row;
    }
}

void ui_ultimate64_create(lv_obj_t *parent)
{
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(parent, 8, 0);
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *action_grid = lv_obj_create(parent);
    lv_obj_remove_style_all(action_grid);
    lv_obj_set_width(action_grid, LV_PCT(100));
    lv_obj_set_height(action_grid, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(action_grid, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(action_grid, 10, 0);
    lv_obj_clear_flag(action_grid, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *row1 = make_grid_row(action_grid);
    make_icon_tile(row1, LV_SYMBOL_LIST, "Menu", on_action_clicked, (void *)"menu_button", lv_palette_main(LV_PALETTE_BLUE));
    make_icon_tile(row1, LV_SYMBOL_PAUSE, "Pause", on_action_clicked, (void *)"pause", lv_palette_main(LV_PALETTE_PURPLE));
    make_icon_tile(row1, LV_SYMBOL_PLAY, "Resume", on_action_clicked, (void *)"resume", lv_palette_main(LV_PALETTE_GREEN));
    make_icon_tile(row1, LV_SYMBOL_POWER, "Power Off", on_power_icon_clicked, nullptr, lv_palette_main(LV_PALETTE_RED));

    lv_obj_t *row2 = make_grid_row(action_grid);
    // LVGL's built-in symbol set has no dedicated wrench glyph - using the
    // gear/settings icon instead, which is the conventional stand-in.
    make_icon_tile(row2, LV_SYMBOL_SETTINGS, "Settings", on_settings_icon_clicked, nullptr, lv_palette_main(LV_PALETTE_BLUE_GREY));
    make_icon_tile(row2, LV_SYMBOL_REFRESH, "Reset", on_action_clicked, (void *)"reset", lv_palette_main(LV_PALETTE_ORANGE));

    // Confirm/cancel dialog for Power Off - built now (setup-time, not from a
    // live callback) alongside everything else on lv_layer_top().
    s_power_confirm = lv_obj_create(lv_layer_top());
    lv_obj_add_flag(s_power_confirm, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(s_power_confirm, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_power_confirm, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_power_confirm, LV_OPA_90, 0);
    lv_obj_set_style_pad_all(s_power_confirm, 24, 0);
    lv_obj_set_flex_flow(s_power_confirm, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_power_confirm, 16, 0);
    lv_obj_set_flex_align(s_power_confirm, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(s_power_confirm, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *confirm_title = lv_label_create(s_power_confirm);
    lv_label_set_text(confirm_title, "Power off the C64 Ultimate?");
    lv_obj_set_style_text_color(confirm_title, lv_color_white(), 0);
    lv_obj_set_style_text_font(confirm_title, &lv_font_montserrat_28, 0);

    lv_obj_t *power_off_btn = lv_button_create(s_power_confirm);
    lv_obj_set_width(power_off_btn, 320);
    lv_obj_set_height(power_off_btn, 80);
    lv_obj_set_style_bg_color(power_off_btn, lv_palette_main(LV_PALETTE_RED), 0);
    lv_obj_set_style_bg_color(power_off_btn, lv_palette_darken(LV_PALETTE_RED, 2), LV_STATE_PRESSED);
    lv_obj_t *power_off_lbl = lv_label_create(power_off_btn);
    lv_label_set_text(power_off_lbl, "POWER OFF");
    lv_obj_set_style_text_font(power_off_lbl, &lv_font_montserrat_28, 0);
    lv_obj_center(power_off_lbl);
    lv_obj_add_event_cb(power_off_btn, on_power_off_confirmed, LV_EVENT_CLICKED, nullptr);

    lv_obj_t *cancel_btn = lv_button_create(s_power_confirm);
    lv_obj_set_width(cancel_btn, 320);
    lv_obj_set_height(cancel_btn, 80);
    lv_obj_t *cancel_lbl = lv_label_create(cancel_btn);
    lv_label_set_text(cancel_lbl, "CANCEL");
    lv_obj_set_style_text_font(cancel_lbl, &lv_font_montserrat_28, 0);
    lv_obj_center(cancel_lbl);
    lv_obj_add_event_cb(cancel_btn, on_power_cancel_clicked, LV_EVENT_CLICKED, nullptr);
}
