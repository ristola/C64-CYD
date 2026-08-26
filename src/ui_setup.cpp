#include "ui_setup.h"

#include <WiFi.h>

#include "app_state.h"
#include "callsign_api.h"
#include "geocode_api.h"

namespace
{
    lv_obj_t *s_overlay = nullptr;
    lv_obj_t *s_callsign_ta = nullptr;
    lv_obj_t *s_details_btn = nullptr;
    lv_obj_t *s_gridsq_label = nullptr;
    lv_obj_t *s_no_internet_label = nullptr;

    lv_obj_t *s_screensaver_switch = nullptr;
    lv_obj_t *s_screensaver_delay_btn = nullptr;
    lv_obj_t *s_screensaver_delay_lbl = nullptr;

    lv_obj_t *s_ss_entry_overlay = nullptr;
    lv_obj_t *s_ss_entry_ta = nullptr;
    lv_obj_t *s_ss_entry_keyboard = nullptr;

    // Wi-Fi connectivity is the closest proxy this app has for "internet
    // reachable" - same assumption the rest of the app already makes (e.g.
    // the status bar's Wi-Fi icon).
    void poll_internet_check(lv_timer_t *)
    {
        bool connected = WiFi.status() == WL_CONNECTED;
        if (connected)
        {
            lv_obj_add_flag(s_no_internet_label, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_state(s_callsign_ta, LV_STATE_DISABLED);
            lv_obj_clear_state(s_details_btn, LV_STATE_DISABLED);
        }
        else
        {
            lv_obj_clear_flag(s_no_internet_label, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_state(s_callsign_ta, LV_STATE_DISABLED);
            lv_obj_add_state(s_details_btn, LV_STATE_DISABLED);
        }
    }

    lv_obj_t *s_entry_overlay = nullptr;
    lv_obj_t *s_entry_ta = nullptr;
    lv_obj_t *s_entry_keyboard = nullptr;

    lv_obj_t *s_license_overlay = nullptr;
    lv_obj_t *s_status_label = nullptr;
    lv_obj_t *s_name_label = nullptr;
    lv_obj_t *s_address_label = nullptr;
    lv_obj_t *s_class_label = nullptr;
    lv_obj_t *s_dates_label = nullptr;
    lv_obj_t *s_frn_label = nullptr;

    void clear_results()
    {
        lv_label_set_text(s_name_label, "");
        lv_label_set_text(s_address_label, "");
        lv_label_set_text(s_class_label, "");
        lv_label_set_text(s_dates_label, "");
        lv_label_set_text(s_frn_label, "");
    }

    // One-shot: geocodes the cached address into a grid square and stores
    // it, so it only ever has to be computed once per callsign.
    void poll_do_geocode(lv_timer_t *timer)
    {
        lv_timer_delete(timer);

        String grid;
        if (address_to_grid_square(g_config.cs_address_line1, g_config.cs_address_line2, grid))
        {
            g_config.grid_square_for = g_config.cs_cached_for;
            g_config.grid_square = grid;
            config_save(g_config);
            lv_label_set_text_fmt(s_gridsq_label, "GridSq: %s", grid.c_str());
        }
        else
        {
            lv_label_set_text(s_gridsq_label, "GridSq: -");
        }
    }

    // Shows the cached grid square if we already have one for this callsign;
    // otherwise, if we at least have a cached address, geocodes it now
    // (async - a real network call). Called after Details and after a
    // successful Refresh, since both are points where address data might
    // have just become available.
    void update_grid_square_display(const String &callsign)
    {
        if (callsign.length() > 0 && g_config.grid_square_for == callsign && g_config.grid_square.length() > 0)
        {
            lv_label_set_text_fmt(s_gridsq_label, "GridSq: %s", g_config.grid_square.c_str());
        }
        else if (callsign.length() > 0 && g_config.cs_cached_for == callsign && g_config.cs_address_line1.length() > 0)
        {
            lv_label_set_text(s_gridsq_label, "GridSq: calculating...");
            lv_timer_create(poll_do_geocode, 10, nullptr);
        }
        else
        {
            lv_label_set_text(s_gridsq_label, "GridSq: -");
        }
    }

    void show_license_results(const String &callsign, const String &name, const String &addr1,
                               const String &addr2, const String &opClass, const String &grant,
                               const String &expiry, const String &frn)
    {
        lv_label_set_text_fmt(s_status_label, "%s - valid", callsign.c_str());
        lv_label_set_text(s_name_label, name.c_str());
        lv_label_set_text_fmt(s_address_label, "%s, %s", addr1.c_str(), addr2.c_str());
        lv_label_set_text_fmt(s_class_label, "Class: %s", opClass.length() ? opClass.c_str() : "-");
        lv_label_set_text_fmt(s_dates_label, "Issued: %s   Expires: %s", grant.c_str(), expiry.c_str());
        lv_label_set_text_fmt(s_frn_label, "FRN: %s", frn.c_str());
    }

    // One-shot: fires once, ~one loop() iteration after Refresh is tapped,
    // so the "Looking up..." status has a chance to actually render before
    // the blocking HTTPS lookup runs.
    void poll_do_refresh(lv_timer_t *timer)
    {
        lv_timer_delete(timer);

        String callsign = lv_textarea_get_text(s_callsign_ta);
        callsign.trim();
        callsign.toUpperCase();

        CallsignInfo info;
        if (!lookup_callsign(callsign, info))
        {
            lv_label_set_text(s_status_label, "Lookup failed - check Wi-Fi/Internet connection");
            return;
        }
        if (!info.found)
        {
            lv_label_set_text(s_status_label, "Callsign not found");
            return;
        }

        show_license_results(info.callsign, info.name, info.addressLine1, info.addressLine2,
                              info.operClass, info.grantDate, info.expiryDate, info.frn);

        // Always store updated valid data.
        g_config.cs_cached_for = info.callsign;
        g_config.cs_name = info.name;
        g_config.cs_address_line1 = info.addressLine1;
        g_config.cs_address_line2 = info.addressLine2;
        g_config.cs_class = info.operClass;
        g_config.cs_grant_date = info.grantDate;
        g_config.cs_expiry_date = info.expiryDate;
        g_config.cs_frn = info.frn;
        config_save(g_config);

        // Fresh address data - (re)geocode rather than trusting any stale
        // cached grid square from a previous address.
        lv_label_set_text(s_gridsq_label, "GridSq: calculating...");
        lv_timer_create(poll_do_geocode, 10, nullptr);
    }

    void on_refresh_clicked(lv_event_t *)
    {
        String callsign = lv_textarea_get_text(s_callsign_ta);
        callsign.trim();
        if (callsign.length() == 0)
        {
            lv_label_set_text(s_status_label, "Enter a callsign first");
            return;
        }

        clear_results();
        lv_label_set_text_fmt(s_status_label, "Looking up %s...", callsign.c_str());
        lv_timer_create(poll_do_refresh, 10, nullptr);
    }

    // Details never hits the network - it just shows whatever was last
    // stored for this callsign (via Refresh), so it's instant.
    void on_details_clicked(lv_event_t *)
    {
        String callsign = lv_textarea_get_text(s_callsign_ta);
        callsign.trim();
        callsign.toUpperCase();

        update_grid_square_display(callsign);

        lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_license_overlay, LV_OBJ_FLAG_HIDDEN);

        if (callsign.length() > 0 && g_config.cs_cached_for == callsign)
        {
            show_license_results(callsign, g_config.cs_name, g_config.cs_address_line1,
                                  g_config.cs_address_line2, g_config.cs_class, g_config.cs_grant_date,
                                  g_config.cs_expiry_date, g_config.cs_frn);
        }
        else
        {
            clear_results();
            lv_label_set_text(s_status_label, "No data yet - tap Refresh");
        }
    }

    void on_license_back_clicked(lv_event_t *)
    {
        lv_obj_add_flag(s_license_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    // Tapping the CallSign field opens a dedicated full-page keyboard entry
    // screen (like the Wi-Fi password page) rather than a small docked
    // keyboard - Cancel discards, the keyboard's own Enter key saves.
    void on_callsign_focused(lv_event_t *)
    {
        lv_textarea_set_text(s_entry_ta, lv_textarea_get_text(s_callsign_ta));
        lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_entry_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    void on_entry_cancel_clicked(lv_event_t *)
    {
        lv_obj_add_flag(s_entry_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    // LVGL's keyboard has two "confirm" keys with different targets: the
    // return-arrow key (end of the middle letter row) fires LV_EVENT_READY
    // only on the bound textarea, while the small checkmark/OK key (bottom
    // row) fires it on the keyboard AND the textarea. Listening on the
    // textarea catches both - listening on the keyboard object itself (as
    // originally written) missed the return-arrow key entirely.
    void on_entry_ready(lv_event_t *)
    {
        String callsign = lv_textarea_get_text(s_entry_ta);
        callsign.trim();
        callsign.toUpperCase();
        lv_textarea_set_text(s_callsign_ta, callsign.c_str());

        g_config.operator_callsign = callsign;
        config_save(g_config);

        lv_obj_add_flag(s_entry_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    void on_back_clicked(lv_event_t *)
    {
        lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    constexpr int kMinScreensaverSec = 5;
    constexpr int kMaxScreensaverSec = 3600;

    void update_screensaver_delay_label()
    {
        lv_label_set_text_fmt(s_screensaver_delay_lbl, "%d sec", g_config.screensaver_timeout_sec);
    }

    void on_screensaver_switch_changed(lv_event_t *e)
    {
        lv_obj_t *sw = static_cast<lv_obj_t *>(lv_event_get_target(e));
        g_config.screensaver_enabled = lv_obj_has_state(sw, LV_STATE_CHECKED);
        config_save(g_config);

        if (g_config.screensaver_enabled)
            lv_obj_clear_state(s_screensaver_delay_btn, LV_STATE_DISABLED);
        else
            lv_obj_add_state(s_screensaver_delay_btn, LV_STATE_DISABLED);
    }

    // Same dedicated full-page entry pattern as the CallSign field, but with
    // a numeric keyboard - built-in LV_KEYBOARD_MODE_NUMBER, not a custom
    // key map (a custom map with a null ctrl_map crashed elsewhere in this
    // app; the built-in numeric mode is proven safe).
    void on_screensaver_delay_clicked(lv_event_t *)
    {
        char buf[8];
        snprintf(buf, sizeof(buf), "%d", g_config.screensaver_timeout_sec);
        lv_textarea_set_text(s_ss_entry_ta, buf);
        lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_ss_entry_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    void on_ss_entry_cancel_clicked(lv_event_t *)
    {
        lv_obj_add_flag(s_ss_entry_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    // Listens on the textarea, not the keyboard - same reasoning as
    // on_entry_ready() above (the return-arrow key only fires READY on the
    // bound textarea).
    void on_ss_entry_ready(lv_event_t *)
    {
        int sec = atoi(lv_textarea_get_text(s_ss_entry_ta));
        if (sec < kMinScreensaverSec)
            sec = kMinScreensaverSec;
        if (sec > kMaxScreensaverSec)
            sec = kMaxScreensaverSec;

        g_config.screensaver_timeout_sec = sec;
        config_save(g_config);
        update_screensaver_delay_label();

        lv_obj_add_flag(s_ss_entry_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    lv_obj_t *make_result_label(lv_obj_t *parent)
    {
        lv_obj_t *lbl = lv_label_create(parent);
        lv_label_set_text(lbl, "");
        lv_obj_set_style_text_color(lbl, lv_color_white(), 0);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_24, 0);
        lv_obj_set_width(lbl, LV_PCT(100));
        return lbl;
    }

    // Shared 3-slot header (left button, centered title, optional right
    // button) - manual alignment, not a flex row with space-between, so the
    // title stays dead-center regardless of the side buttons' widths.
    lv_obj_t *make_header(lv_obj_t *parent, const char *title_text)
    {
        lv_obj_t *header = lv_obj_create(parent);
        lv_obj_remove_style_all(header);
        lv_obj_set_width(header, LV_PCT(100));
        lv_obj_set_height(header, 56);
        lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *title = lv_label_create(header);
        lv_label_set_text(title, title_text);
        lv_obj_set_style_text_color(title, lv_color_white(), 0);
        lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
        lv_obj_align(title, LV_ALIGN_CENTER, 0, 0);

        return header;
    }
}

void ui_setup_build_pool()
{
    s_overlay = lv_obj_create(lv_layer_top());
    lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(s_overlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_overlay, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(s_overlay, 16, 0);
    lv_obj_set_flex_flow(s_overlay, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_overlay, 12, 0);
    lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *header_row = make_header(s_overlay, "Setup");
    lv_obj_t *back_btn = lv_button_create(header_row);
    lv_obj_set_size(back_btn, 100, 56);
    lv_obj_align(back_btn, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *back_lbl = lv_label_create(back_btn);
    lv_label_set_text(back_lbl, "Back");
    lv_obj_set_style_text_font(back_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(back_lbl);
    lv_obj_add_event_cb(back_btn, on_back_clicked, LV_EVENT_CLICKED, nullptr);

    lv_obj_t *callsign_row = lv_obj_create(s_overlay);
    lv_obj_remove_style_all(callsign_row);
    lv_obj_set_width(callsign_row, LV_PCT(100));
    lv_obj_set_height(callsign_row, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(callsign_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(callsign_row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(callsign_row, 10, 0);

    lv_obj_t *cs_label = lv_label_create(callsign_row);
    lv_label_set_text(cs_label, "CallSign:");
    lv_obj_set_style_text_color(cs_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(cs_label, &lv_font_montserrat_24, 0);

    s_callsign_ta = lv_textarea_create(callsign_row);
    lv_obj_set_flex_grow(s_callsign_ta, 1);
    lv_textarea_set_one_line(s_callsign_ta, true);
    lv_textarea_set_placeholder_text(s_callsign_ta, "Ex. N4LDR");
    lv_obj_set_style_text_font(s_callsign_ta, &lv_font_montserrat_24, 0);
    lv_obj_add_event_cb(s_callsign_ta, on_callsign_focused, LV_EVENT_FOCUSED, nullptr);

    s_details_btn = lv_button_create(callsign_row);
    lv_obj_set_size(s_details_btn, 150, 56);
    lv_obj_t *details_lbl = lv_label_create(s_details_btn);
    lv_label_set_text(details_lbl, "Details");
    lv_obj_set_style_text_font(details_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(details_lbl);
    lv_obj_add_event_cb(s_details_btn, on_details_clicked, LV_EVENT_CLICKED, nullptr);

    s_gridsq_label = lv_label_create(s_overlay);
    lv_label_set_text(s_gridsq_label, "GridSq: -");
    lv_obj_set_style_text_color(s_gridsq_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(s_gridsq_label, &lv_font_montserrat_24, 0);
    lv_obj_set_width(s_gridsq_label, LV_PCT(100));

    lv_obj_t *screensaver_row = lv_obj_create(s_overlay);
    lv_obj_remove_style_all(screensaver_row);
    lv_obj_set_width(screensaver_row, LV_PCT(100));
    lv_obj_set_height(screensaver_row, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(screensaver_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(screensaver_row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(screensaver_row, 10, 0);

    lv_obj_t *ss_label = lv_label_create(screensaver_row);
    lv_label_set_text(ss_label, "Screen Saver:");
    lv_obj_set_style_text_color(ss_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(ss_label, &lv_font_montserrat_24, 0);

    s_screensaver_switch = lv_switch_create(screensaver_row);
    lv_obj_add_event_cb(s_screensaver_switch, on_screensaver_switch_changed, LV_EVENT_VALUE_CHANGED, nullptr);

    lv_obj_t *ss_spacer = lv_obj_create(screensaver_row);
    lv_obj_remove_style_all(ss_spacer);
    lv_obj_set_flex_grow(ss_spacer, 1);

    lv_obj_t *ss_delay_label = lv_label_create(screensaver_row);
    lv_label_set_text(ss_delay_label, "Delay:");
    lv_obj_set_style_text_color(ss_delay_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(ss_delay_label, &lv_font_montserrat_24, 0);

    s_screensaver_delay_btn = lv_button_create(screensaver_row);
    lv_obj_set_size(s_screensaver_delay_btn, 150, 56);
    s_screensaver_delay_lbl = lv_label_create(s_screensaver_delay_btn);
    lv_label_set_text(s_screensaver_delay_lbl, "60 sec");
    lv_obj_set_style_text_font(s_screensaver_delay_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(s_screensaver_delay_lbl);
    lv_obj_add_event_cb(s_screensaver_delay_btn, on_screensaver_delay_clicked, LV_EVENT_CLICKED, nullptr);

    // Centered over the whole page regardless of the column flex flow above
    // - IGNORE_LAYOUT excludes it from that layout so lv_obj_center() can
    // position it against the full overlay instead of falling in line.
    s_no_internet_label = lv_label_create(s_overlay);
    lv_label_set_text(s_no_internet_label, "Internet is required!");
    lv_obj_set_style_text_color(s_no_internet_label, lv_palette_main(LV_PALETTE_RED), 0);
    lv_obj_set_style_text_font(s_no_internet_label, &lv_font_montserrat_34, 0);
    lv_obj_add_flag(s_no_internet_label, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_add_flag(s_no_internet_label, LV_OBJ_FLAG_HIDDEN);
    lv_obj_center(s_no_internet_label);

    lv_timer_create(poll_internet_check, 1000, nullptr);

    // Dedicated full-page keyboard entry screen for the CallSign field.
    s_entry_overlay = lv_obj_create(lv_layer_top());
    lv_obj_add_flag(s_entry_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(s_entry_overlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_entry_overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_entry_overlay, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(s_entry_overlay, 16, 0);
    lv_obj_set_flex_flow(s_entry_overlay, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_entry_overlay, 12, 0);
    lv_obj_clear_flag(s_entry_overlay, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *entry_header = make_header(s_entry_overlay, "Enter Callsign");
    lv_obj_t *cancel_btn = lv_button_create(entry_header);
    lv_obj_set_size(cancel_btn, 120, 56);
    lv_obj_align(cancel_btn, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *cancel_lbl = lv_label_create(cancel_btn);
    lv_label_set_text(cancel_lbl, "Cancel");
    lv_obj_set_style_text_font(cancel_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(cancel_lbl);
    lv_obj_add_event_cb(cancel_btn, on_entry_cancel_clicked, LV_EVENT_CLICKED, nullptr);

    s_entry_ta = lv_textarea_create(s_entry_overlay);
    lv_obj_set_width(s_entry_ta, LV_PCT(100));
    lv_textarea_set_one_line(s_entry_ta, true);
    lv_obj_set_style_text_font(s_entry_ta, &lv_font_montserrat_28, 0);

    // Alphanumeric (letters + a numbers row reachable via the keyboard's
    // own "123" toggle key) - callsigns mix both, e.g. "K1JT".
    s_entry_keyboard = lv_keyboard_create(s_entry_overlay);
    lv_keyboard_set_mode(s_entry_keyboard, LV_KEYBOARD_MODE_TEXT_UPPER);
    lv_keyboard_set_textarea(s_entry_keyboard, s_entry_ta);
    lv_obj_set_flex_grow(s_entry_keyboard, 1);
    lv_obj_add_event_cb(s_entry_ta, on_entry_ready, LV_EVENT_READY, nullptr);

    // Dedicated full-page numeric entry screen for the screen saver delay.
    s_ss_entry_overlay = lv_obj_create(lv_layer_top());
    lv_obj_add_flag(s_ss_entry_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(s_ss_entry_overlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_ss_entry_overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_ss_entry_overlay, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(s_ss_entry_overlay, 16, 0);
    lv_obj_set_flex_flow(s_ss_entry_overlay, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_ss_entry_overlay, 12, 0);
    lv_obj_clear_flag(s_ss_entry_overlay, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *ss_entry_header = make_header(s_ss_entry_overlay, "Enter Delay (sec)");
    lv_obj_t *ss_cancel_btn = lv_button_create(ss_entry_header);
    lv_obj_set_size(ss_cancel_btn, 120, 56);
    lv_obj_align(ss_cancel_btn, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *ss_cancel_lbl = lv_label_create(ss_cancel_btn);
    lv_label_set_text(ss_cancel_lbl, "Cancel");
    lv_obj_set_style_text_font(ss_cancel_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(ss_cancel_lbl);
    lv_obj_add_event_cb(ss_cancel_btn, on_ss_entry_cancel_clicked, LV_EVENT_CLICKED, nullptr);

    s_ss_entry_ta = lv_textarea_create(s_ss_entry_overlay);
    lv_obj_set_width(s_ss_entry_ta, LV_PCT(100));
    lv_textarea_set_one_line(s_ss_entry_ta, true);
    lv_obj_set_style_text_font(s_ss_entry_ta, &lv_font_montserrat_28, 0);

    s_ss_entry_keyboard = lv_keyboard_create(s_ss_entry_overlay);
    lv_keyboard_set_mode(s_ss_entry_keyboard, LV_KEYBOARD_MODE_NUMBER);
    lv_keyboard_set_textarea(s_ss_entry_keyboard, s_ss_entry_ta);
    lv_obj_set_flex_grow(s_ss_entry_keyboard, 1);
    lv_obj_add_event_cb(s_ss_entry_ta, on_ss_entry_ready, LV_EVENT_READY, nullptr);

    // Dedicated License Information page - Details shows cached data
    // instantly; Refresh does the actual (network) lookup.
    s_license_overlay = lv_obj_create(lv_layer_top());
    lv_obj_add_flag(s_license_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(s_license_overlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_license_overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_license_overlay, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(s_license_overlay, 16, 0);
    lv_obj_set_flex_flow(s_license_overlay, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_license_overlay, 12, 0);
    lv_obj_clear_flag(s_license_overlay, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *license_header = make_header(s_license_overlay, "License Information");
    lv_obj_t *license_back_btn = lv_button_create(license_header);
    lv_obj_set_size(license_back_btn, 100, 56);
    lv_obj_align(license_back_btn, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *license_back_lbl = lv_label_create(license_back_btn);
    lv_label_set_text(license_back_lbl, "Back");
    lv_obj_set_style_text_font(license_back_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(license_back_lbl);
    lv_obj_add_event_cb(license_back_btn, on_license_back_clicked, LV_EVENT_CLICKED, nullptr);

    lv_obj_t *refresh_btn = lv_button_create(license_header);
    lv_obj_set_size(refresh_btn, 120, 56);
    lv_obj_align(refresh_btn, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_t *refresh_lbl = lv_label_create(refresh_btn);
    lv_label_set_text(refresh_lbl, LV_SYMBOL_REFRESH " Refresh");
    lv_obj_set_style_text_font(refresh_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(refresh_lbl);
    lv_obj_add_event_cb(refresh_btn, on_refresh_clicked, LV_EVENT_CLICKED, nullptr);

    s_status_label = lv_label_create(s_license_overlay);
    lv_label_set_text(s_status_label, "");
    lv_obj_set_style_text_color(s_status_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(s_status_label, &lv_font_montserrat_24, 0);
    lv_obj_set_width(s_status_label, LV_PCT(100));

    s_name_label = make_result_label(s_license_overlay);
    s_address_label = make_result_label(s_license_overlay);
    s_class_label = make_result_label(s_license_overlay);
    s_dates_label = make_result_label(s_license_overlay);
    s_frn_label = make_result_label(s_license_overlay);
}

void ui_setup_show()
{
    // Restores whatever callsign was saved last time, rather than starting
    // blank every time the page is opened.
    lv_textarea_set_text(s_callsign_ta, g_config.operator_callsign.c_str());

    // Cache-only (no network call just from opening this page) - if a grid
    // square isn't already stored for this callsign, leave the "-"
    // placeholder; Details/Refresh are what actually fetch/compute it.
    if (g_config.operator_callsign.length() > 0 && g_config.grid_square_for == g_config.operator_callsign &&
        g_config.grid_square.length() > 0)
        lv_label_set_text_fmt(s_gridsq_label, "GridSq: %s", g_config.grid_square.c_str());
    else
        lv_label_set_text(s_gridsq_label, "GridSq: -");

    if (g_config.screensaver_enabled)
    {
        lv_obj_add_state(s_screensaver_switch, LV_STATE_CHECKED);
        lv_obj_clear_state(s_screensaver_delay_btn, LV_STATE_DISABLED);
    }
    else
    {
        lv_obj_clear_state(s_screensaver_switch, LV_STATE_CHECKED);
        lv_obj_add_state(s_screensaver_delay_btn, LV_STATE_DISABLED);
    }
    update_screensaver_delay_label();

    lv_obj_add_flag(s_entry_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_ss_entry_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_license_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
}
