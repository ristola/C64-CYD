#include "ui_ultimate_setup.h"

#include <WiFi.h>

#include "app_state.h"
#include "config.h"
#include "ultimate_api.h"

namespace
{
    lv_obj_t *s_overlay = nullptr;
    lv_obj_t *s_status_label = nullptr;
    lv_obj_t *s_host_ta = nullptr;
    lv_obj_t *s_password_ta = nullptr;
    lv_obj_t *s_keyboard = nullptr;

    lv_obj_t *s_ip_overlay = nullptr;
    lv_obj_t *s_ip_display = nullptr;
    char s_ip_buffer[40] = {0};

    IPAddress s_scan_base;
    int s_scan_host = 1;

    // LVGL's keyboard widget recognizes a button labelled "Enter" (or
    // LV_SYMBOL_OK/NEW_LINE) and fires LV_EVENT_READY on both itself and the
    // bound textarea when pressed - hide the popup on that, so entering a
    // value and confirming closes it in one step.
    void on_keyboard_ready(lv_event_t *)
    {
        lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_keyboard_set_textarea(s_keyboard, nullptr);
    }

    void on_password_focused(lv_event_t *)
    {
        lv_keyboard_set_mode(s_keyboard, LV_KEYBOARD_MODE_TEXT_LOWER);
        lv_keyboard_set_textarea(s_keyboard, s_password_ta);
        lv_obj_clear_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    }

    void on_toggle_password(lv_event_t *e)
    {
        lv_obj_t *cb = static_cast<lv_obj_t *>(lv_event_get_target(e));
        lv_textarea_set_password_mode(s_password_ta, !lv_obj_has_state(cb, LV_STATE_CHECKED));
    }

    // Host IP field opens a dedicated full-page numeric entry screen rather
    // than a docked keyboard - large, easy-to-hit digit buttons, and it
    // sidesteps lv_keyboard's custom-map path entirely (a prior custom
    // numeric layout there crashed the board on focus).
    void on_host_clicked(lv_event_t *)
    {
        strncpy(s_ip_buffer, lv_textarea_get_text(s_host_ta), sizeof(s_ip_buffer) - 1);
        s_ip_buffer[sizeof(s_ip_buffer) - 1] = '\0';
        lv_label_set_text(s_ip_display, s_ip_buffer);
        lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_ip_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    void on_ip_digit_clicked(lv_event_t *e)
    {
        const char *digit = static_cast<const char *>(lv_event_get_user_data(e));
        size_t len = strlen(s_ip_buffer);
        if (len + 1 < sizeof(s_ip_buffer))
        {
            s_ip_buffer[len] = digit[0];
            s_ip_buffer[len + 1] = '\0';
            lv_label_set_text(s_ip_display, s_ip_buffer);
        }
    }

    void on_ip_backspace_clicked(lv_event_t *)
    {
        size_t len = strlen(s_ip_buffer);
        if (len > 0)
        {
            s_ip_buffer[len - 1] = '\0';
            lv_label_set_text(s_ip_display, s_ip_buffer);
        }
    }

    void on_ip_back_clicked(lv_event_t *)
    {
        lv_obj_add_flag(s_ip_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    void on_ip_enter_clicked(lv_event_t *)
    {
        lv_textarea_set_text(s_host_ta, s_ip_buffer);
        lv_obj_add_flag(s_ip_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    // The Ultimate has no mDNS/UPnP discovery, so probe each host on the
    // local /24 subnet's GET /v1/info (documented, unauthenticated) one at a
    // time from an LVGL timer - a serial blocking scan would freeze touch
    // handling for the whole scan.
    void poll_ultimate_scan(lv_timer_t *timer)
    {
        if (s_scan_host > 254)
        {
            lv_label_set_text(s_status_label, "Not found on network - enter host manually");
            lv_timer_delete(timer);
            return;
        }

        IPAddress candidate = s_scan_base;
        candidate[3] = s_scan_host;
        String candidateStr = candidate.toString();
        s_scan_host++;

        if (candidate == WiFi.localIP())
            return;

        lv_label_set_text_fmt(s_status_label, "Scanning %s... (%d/254)",
                               candidateStr.c_str(), s_scan_host - 1);

        UltimateInfo info;
        if (ultimate_probe_host(candidateStr, info))
        {
            lv_textarea_set_text(s_host_ta, candidateStr.c_str());
            lv_label_set_text_fmt(s_status_label, "Found %s at %s", info.product.c_str(), candidateStr.c_str());
            lv_timer_delete(timer);
        }
    }

    void on_scan_clicked(lv_event_t *)
    {
        if (WiFi.status() != WL_CONNECTED)
        {
            lv_label_set_text(s_status_label, "Connect to Wi-Fi first");
            return;
        }
        s_scan_base = WiFi.localIP();
        s_scan_base[3] = 0;
        s_scan_host = 1;
        lv_label_set_text(s_status_label, "Scanning for Ultimate...");
        lv_timer_create(poll_ultimate_scan, 20, nullptr);
    }

    void on_save_clicked(lv_event_t *)
    {
        g_config.ultimate_host = lv_textarea_get_text(s_host_ta);
        g_config.ultimate_password = lv_textarea_get_text(s_password_ta);
        config_save(g_config);
        lv_label_set_text(s_status_label, "Saved.");
    }

    void on_back_clicked(lv_event_t *)
    {
        lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_keyboard_set_textarea(s_keyboard, nullptr);
        lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    lv_obj_t *make_ip_key(lv_obj_t *parent, const char *label, const char *digit)
    {
        lv_obj_t *btn = lv_button_create(parent);
        lv_obj_set_flex_grow(btn, 1);
        lv_obj_set_height(btn, 56);
        lv_obj_t *lbl = lv_label_create(btn);
        lv_label_set_text(lbl, label);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_28, 0);
        lv_obj_center(lbl);
        lv_obj_add_event_cb(btn, on_ip_digit_clicked, LV_EVENT_CLICKED, const_cast<char *>(digit));
        return btn;
    }

    lv_obj_t *make_ip_row(lv_obj_t *parent)
    {
        lv_obj_t *row = lv_obj_create(parent);
        lv_obj_remove_style_all(row);
        lv_obj_set_width(row, LV_PCT(100));
        lv_obj_set_height(row, 56);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_style_pad_column(row, 6, 0);
        return row;
    }
}

void ui_ultimate_setup_build_pool()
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

    lv_obj_t *title = lv_label_create(s_overlay);
    lv_label_set_text(title, "Ultimate Host");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);

    s_host_ta = lv_textarea_create(s_overlay);
    lv_obj_set_width(s_host_ta, LV_PCT(100));
    lv_textarea_set_one_line(s_host_ta, true);
    lv_textarea_set_placeholder_text(s_host_ta, "Hostname or IP");
    lv_obj_set_style_text_font(s_host_ta, &lv_font_montserrat_24, 0);
    lv_obj_add_event_cb(s_host_ta, on_host_clicked, LV_EVENT_CLICKED, nullptr);

    s_password_ta = lv_textarea_create(s_overlay);
    lv_obj_set_width(s_password_ta, LV_PCT(100));
    lv_textarea_set_one_line(s_password_ta, true);
    lv_textarea_set_password_mode(s_password_ta, true);
    lv_textarea_set_placeholder_text(s_password_ta, "X-Password (optional)");
    lv_obj_set_style_text_font(s_password_ta, &lv_font_montserrat_24, 0);
    lv_obj_add_event_cb(s_password_ta, on_password_focused, LV_EVENT_FOCUSED, nullptr);

    lv_obj_t *show_cb = lv_checkbox_create(s_overlay);
    lv_checkbox_set_text(show_cb, "Show password");
    lv_obj_add_event_cb(show_cb, on_toggle_password, LV_EVENT_VALUE_CHANGED, nullptr);

    s_status_label = lv_label_create(s_overlay);
    lv_label_set_text(s_status_label, "");
    lv_obj_set_style_text_color(s_status_label, lv_color_white(), 0);
    lv_obj_set_width(s_status_label, LV_PCT(100));

    lv_obj_t *scan_btn = lv_button_create(s_overlay);
    lv_obj_set_width(scan_btn, LV_PCT(100));
    lv_obj_set_height(scan_btn, 70);
    lv_obj_t *scan_lbl = lv_label_create(scan_btn);
    lv_label_set_text(scan_lbl, LV_SYMBOL_REFRESH " Scan for Ultimate...");
    lv_obj_set_style_text_font(scan_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(scan_lbl);
    lv_obj_add_event_cb(scan_btn, on_scan_clicked, LV_EVENT_CLICKED, nullptr);

    lv_obj_t *btn_row = lv_obj_create(s_overlay);
    lv_obj_remove_style_all(btn_row);
    lv_obj_set_width(btn_row, LV_PCT(100));
    lv_obj_set_height(btn_row, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(btn_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(btn_row, 8, 0);

    lv_obj_t *save_btn = lv_button_create(btn_row);
    lv_obj_set_flex_grow(save_btn, 1);
    lv_obj_set_height(save_btn, 70);
    lv_obj_t *save_lbl = lv_label_create(save_btn);
    lv_label_set_text(save_lbl, "Save");
    lv_obj_set_style_text_font(save_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(save_lbl);
    lv_obj_add_event_cb(save_btn, on_save_clicked, LV_EVENT_CLICKED, nullptr);

    lv_obj_t *back_btn = lv_button_create(btn_row);
    lv_obj_set_flex_grow(back_btn, 1);
    lv_obj_set_height(back_btn, 70);
    lv_obj_t *back_lbl = lv_label_create(back_btn);
    lv_label_set_text(back_lbl, "Back");
    lv_obj_set_style_text_font(back_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(back_lbl);
    lv_obj_add_event_cb(back_btn, on_back_clicked, LV_EVENT_CLICKED, nullptr);

    s_keyboard = lv_keyboard_create(s_overlay);
    lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_flex_grow(s_keyboard, 1);
    lv_obj_add_event_cb(s_keyboard, on_keyboard_ready, LV_EVENT_READY, nullptr);

    // Full-page numeric IP entry.
    s_ip_overlay = lv_obj_create(lv_layer_top());
    lv_obj_add_flag(s_ip_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(s_ip_overlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_ip_overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_ip_overlay, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(s_ip_overlay, 12, 0);
    lv_obj_set_flex_flow(s_ip_overlay, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_ip_overlay, 6, 0);
    lv_obj_clear_flag(s_ip_overlay, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *header = lv_obj_create(s_ip_overlay);
    lv_obj_remove_style_all(header);
    lv_obj_set_width(header, LV_PCT(100));
    lv_obj_set_height(header, 44);
    lv_obj_set_flex_flow(header, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(header, 12, 0);

    lv_obj_t *ip_back_btn = lv_button_create(header);
    lv_obj_set_size(ip_back_btn, 60, 44);
    lv_obj_t *ip_back_lbl = lv_label_create(ip_back_btn);
    lv_label_set_text(ip_back_lbl, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_font(ip_back_lbl, &lv_font_montserrat_28, 0);
    lv_obj_center(ip_back_lbl);
    lv_obj_add_event_cb(ip_back_btn, on_ip_back_clicked, LV_EVENT_CLICKED, nullptr);

    lv_obj_t *ip_title = lv_label_create(header);
    lv_label_set_text(ip_title, "Host IP");
    lv_obj_set_style_text_color(ip_title, lv_color_white(), 0);
    lv_obj_set_style_text_font(ip_title, &lv_font_montserrat_28, 0);

    s_ip_display = lv_label_create(s_ip_overlay);
    lv_label_set_text(s_ip_display, "");
    lv_obj_set_style_text_color(s_ip_display, lv_color_white(), 0);
    lv_obj_set_style_text_font(s_ip_display, &lv_font_montserrat_28, 0);
    lv_obj_set_width(s_ip_display, LV_PCT(100));
    lv_obj_set_height(s_ip_display, 56);
    lv_obj_set_style_bg_color(s_ip_display, lv_palette_darken(LV_PALETTE_GREY, 3), 0);
    lv_obj_set_style_bg_opa(s_ip_display, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(s_ip_display, 8, 0);

    lv_obj_t *row1 = make_ip_row(s_ip_overlay);
    make_ip_key(row1, "1", "1");
    make_ip_key(row1, "2", "2");
    make_ip_key(row1, "3", "3");

    lv_obj_t *row2 = make_ip_row(s_ip_overlay);
    make_ip_key(row2, "4", "4");
    make_ip_key(row2, "5", "5");
    make_ip_key(row2, "6", "6");

    lv_obj_t *row3 = make_ip_row(s_ip_overlay);
    make_ip_key(row3, "7", "7");
    make_ip_key(row3, "8", "8");
    make_ip_key(row3, "9", "9");

    lv_obj_t *row4 = make_ip_row(s_ip_overlay);
    make_ip_key(row4, ".", ".");
    make_ip_key(row4, "0", "0");
    lv_obj_t *bksp_btn = lv_button_create(row4);
    lv_obj_set_flex_grow(bksp_btn, 1);
    lv_obj_set_height(bksp_btn, 56);
    lv_obj_t *bksp_lbl = lv_label_create(bksp_btn);
    lv_label_set_text(bksp_lbl, LV_SYMBOL_BACKSPACE);
    lv_obj_set_style_text_font(bksp_lbl, &lv_font_montserrat_28, 0);
    lv_obj_center(bksp_lbl);
    lv_obj_add_event_cb(bksp_btn, on_ip_backspace_clicked, LV_EVENT_CLICKED, nullptr);

    lv_obj_t *enter_btn = lv_button_create(s_ip_overlay);
    lv_obj_set_width(enter_btn, LV_PCT(100));
    lv_obj_set_height(enter_btn, 64);
    lv_obj_t *enter_lbl = lv_label_create(enter_btn);
    lv_label_set_text(enter_lbl, "Enter");
    lv_obj_set_style_text_font(enter_lbl, &lv_font_montserrat_28, 0);
    lv_obj_center(enter_lbl);
    lv_obj_add_event_cb(enter_btn, on_ip_enter_clicked, LV_EVENT_CLICKED, nullptr);
}

void ui_ultimate_setup_show()
{
    lv_textarea_set_text(s_host_ta, g_config.ultimate_host.c_str());
    lv_textarea_set_text(s_password_ta, g_config.ultimate_password.c_str());
    lv_label_set_text(s_status_label, "");
    lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_ip_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
}
