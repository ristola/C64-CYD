#include "ui_shell.h"

#include <WiFi.h>

#include "app_state.h"
#include "espnow_state.h"
#include "generated/espnow_icon.h"
#include "ultimate_api.h"
#include "ui_espnow.h"
#include "ui_setup.h"
#include "ui_ultimate_setup.h"
#include "ui_wifi_setup.h"

namespace
{
    lv_obj_t *s_drawer = nullptr;
    lv_obj_t *s_wifi_bar1 = nullptr;
    lv_obj_t *s_wifi_bar2 = nullptr;
    lv_obj_t *s_wifi_bar3 = nullptr;
    lv_obj_t *s_wifi_bar4 = nullptr;
    lv_obj_t *s_wifi_badge = nullptr;
    lv_obj_t *s_espnow_icon_wrap = nullptr;
    lv_obj_t *s_ultimate_label = nullptr;
    bool s_wifi_was_connected = false;
    bool s_status_override_active = false;
    bool s_home_tab_active = false;

    // RSSI (dBm, more negative = weaker) -> how many of the 4 bars light up.
    // Thresholds are the common rule-of-thumb breakpoints for Wi-Fi signal
    // quality (-55/-65/-75dBm), not anything from a spec.
    int signal_level_from_rssi(int32_t rssi)
    {
        if (rssi >= -55)
            return 4;
        if (rssi >= -65)
            return 3;
        if (rssi >= -75)
            return 2;
        return 1;
    }

    // level 0 (disconnected) = all bars dim grey; each additional level lights
    // one more bar green, bottom-up - so "connected" always reads as at least
    // one green bar, and signal strength is however many more are lit.
    void update_signal_bars(int level)
    {
        static int s_last_level = -1;
        if (level == s_last_level)
            return;
        s_last_level = level;

        lv_color_t on = lv_palette_main(LV_PALETTE_GREEN);
        lv_color_t off = lv_palette_darken(LV_PALETTE_GREY, 2);
        lv_obj_set_style_bg_color(s_wifi_bar1, level >= 1 ? on : off, 0);
        lv_obj_set_style_bg_color(s_wifi_bar2, level >= 2 ? on : off, 0);
        lv_obj_set_style_bg_color(s_wifi_bar3, level >= 3 ? on : off, 0);
        lv_obj_set_style_bg_color(s_wifi_bar4, level >= 4 ? on : off, 0);
    }

    // "Not connected" is a small red X badge layered over the bars.
    void poll_wifi_status(lv_timer_t *)
    {
        bool connected = WiFi.status() == WL_CONNECTED;

        if (connected != s_wifi_was_connected)
        {
            s_wifi_was_connected = connected;

            if (connected)
                lv_obj_add_flag(s_wifi_badge, LV_OBJ_FLAG_HIDDEN);
            else
                lv_obj_clear_flag(s_wifi_badge, LV_OBJ_FLAG_HIDDEN);

            // ESP NOW icon only shows once both are true: Wi-Fi connected and
            // ESP-NOW actually initialized (espnow_is_enabled() is set once
            // at boot and never changes afterward, so Wi-Fi's state is the
            // only part that needs re-checking here).
            if (connected && espnow_is_enabled())
                lv_obj_clear_flag(s_espnow_icon_wrap, LV_OBJ_FLAG_HIDDEN);
            else
                lv_obj_add_flag(s_espnow_icon_wrap, LV_OBJ_FLAG_HIDDEN);
        }

        // Runs every tick (not just on connect/disconnect) since RSSI drifts
        // continuously while connected - update_signal_bars() itself skips
        // the redraw if the bar count hasn't actually changed.
        update_signal_bars(connected ? signal_level_from_rssi(WiFi.RSSI()) : 0);
    }

    void poll_ultimate_status(lv_timer_t *)
    {
        if (s_status_override_active)
            return;

        if (s_home_tab_active)
        {
            lv_label_set_text(s_ultimate_label, "C64 Ultimate");
            return;
        }

        UltimateInfo info;
        if (ultimate_get_info(g_config, info))
            lv_label_set_text_fmt(s_ultimate_label, "%s @ %s (fw %s)",
                                   info.product.c_str(), g_config.ultimate_host.c_str(),
                                   info.firmware_version.c_str());
        else
            lv_label_set_text_fmt(s_ultimate_label, "Ultimate: unreachable (%s)",
                                   g_config.ultimate_host.length() ? g_config.ultimate_host.c_str() : "not configured");
    }

    // Tap while connected -> disconnect. Hold ~1s while disconnected ->
    // reconnect to the last-used network. Both handlers guard on the actual
    // current WiFi.status() rather than which specific event fired, since a
    // hold-then-release can end up sending both LONG_PRESSED and CLICKED for
    // the same gesture - checking real state keeps that harmless either way.
    // The icon itself updates on the next poll_wifi_status tick (<=1s),
    // same as it already does for any other connection change.
    void on_wifi_icon_clicked(lv_event_t *)
    {
        if (WiFi.status() == WL_CONNECTED)
            WiFi.disconnect(true);
    }

    void on_wifi_icon_long_pressed(lv_event_t *)
    {
        if (WiFi.status() != WL_CONNECTED)
            app_wifi_apply();
    }

    void on_menu_clicked(lv_event_t *)
    {
        lv_obj_clear_flag(s_drawer, LV_OBJ_FLAG_HIDDEN);
    }

    void on_drawer_close_clicked(lv_event_t *)
    {
        lv_obj_add_flag(s_drawer, LV_OBJ_FLAG_HIDDEN);
    }

    void on_drawer_wifi_clicked(lv_event_t *)
    {
        lv_obj_add_flag(s_drawer, LV_OBJ_FLAG_HIDDEN);
        ui_wifi_setup_show();
    }

    void on_drawer_ultimate_clicked(lv_event_t *)
    {
        lv_obj_add_flag(s_drawer, LV_OBJ_FLAG_HIDDEN);
        ui_ultimate_setup_show();
    }

    void on_drawer_setup_clicked(lv_event_t *)
    {
        lv_obj_add_flag(s_drawer, LV_OBJ_FLAG_HIDDEN);
        ui_setup_show();
    }

    void on_drawer_espnow_clicked(lv_event_t *)
    {
        lv_obj_add_flag(s_drawer, LV_OBJ_FLAG_HIDDEN);
        ui_espnow_show();
    }

    lv_obj_t *make_drawer_btn(lv_obj_t *parent, const char *text, lv_event_cb_t cb)
    {
        lv_obj_t *btn = lv_button_create(parent);
        lv_obj_set_width(btn, LV_PCT(100));
        lv_obj_set_height(btn, 80);
        lv_obj_t *lbl = lv_label_create(btn);
        lv_label_set_text(lbl, text);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_28, 0);
        lv_obj_center(lbl);
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, nullptr);
        return btn;
    }
}

void ui_shell_create(lv_obj_t *parent)
{
    lv_obj_t *top_bar = lv_obj_create(parent);
    lv_obj_remove_style_all(top_bar);
    lv_obj_set_width(top_bar, LV_PCT(100));
    lv_obj_set_height(top_bar, 56);
    lv_obj_set_style_pad_all(top_bar, 8, 0);
    lv_obj_set_style_bg_color(top_bar, lv_palette_darken(LV_PALETTE_GREY, 3), 0);
    lv_obj_set_style_bg_opa(top_bar, LV_OPA_COVER, 0);
    lv_obj_clear_flag(top_bar, LV_OBJ_FLAG_SCROLLABLE);

    // Manual alignment, not a flex row: the Ultimate status label needs to
    // sit dead-center on the bar regardless of the menu button and Wi-Fi
    // icon's differing widths, which flex's space-between only approximates.
    lv_obj_t *menu_btn = lv_button_create(top_bar);
    lv_obj_set_size(menu_btn, 48, 48);
    lv_obj_align(menu_btn, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_opa(menu_btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(menu_btn, LV_OPA_TRANSP, LV_STATE_PRESSED);
    lv_obj_set_style_shadow_opa(menu_btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_opa(menu_btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_outline_opa(menu_btn, LV_OPA_TRANSP, 0);
    lv_obj_t *menu_icon = lv_label_create(menu_btn);
    lv_label_set_text(menu_icon, LV_SYMBOL_LIST);
    lv_obj_set_style_text_color(menu_icon, lv_color_white(), 0);
    lv_obj_set_style_text_font(menu_icon, &lv_font_montserrat_28, 0);
    lv_obj_center(menu_icon);
    lv_obj_add_event_cb(menu_btn, on_menu_clicked, LV_EVENT_CLICKED, nullptr);

    s_ultimate_label = lv_label_create(top_bar);
    lv_label_set_text(s_ultimate_label, "Ultimate: -");
    lv_obj_set_style_text_color(s_ultimate_label, lv_color_white(), 0);
    // Largest montserrat size (34, line height 38px) that still fits inside
    // the bar's 56px height minus its 8px top/bottom padding (40px content).
    lv_obj_set_style_text_font(s_ultimate_label, &lv_font_montserrat_34, 0);
    lv_obj_align(s_ultimate_label, LV_ALIGN_CENTER, 0, 0);

    lv_obj_t *wifi_wrap = lv_obj_create(top_bar);
    lv_obj_remove_style_all(wifi_wrap);
    lv_obj_set_size(wifi_wrap, 32, 32);
    lv_obj_align(wifi_wrap, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_clear_flag(wifi_wrap, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(wifi_wrap, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(wifi_wrap, on_wifi_icon_clicked, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(wifi_wrap, on_wifi_icon_long_pressed, LV_EVENT_LONG_PRESSED, nullptr);

    // Custom 3-bar signal graphic (not the single-glyph LV_SYMBOL_WIFI icon)
    // so each bar can be colored independently by signal strength - bottom-
    // aligned so bars of increasing height sit on a common baseline.
    auto make_signal_bar = [&](int16_t w, int16_t h, int16_t x) {
        lv_obj_t *bar = lv_obj_create(wifi_wrap);
        lv_obj_remove_style_all(bar);
        lv_obj_set_size(bar, w, h);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(bar, lv_palette_darken(LV_PALETTE_GREY, 2), 0);
        lv_obj_align(bar, LV_ALIGN_BOTTOM_LEFT, x, -3);
        return bar;
    };
    s_wifi_bar1 = make_signal_bar(5, 6, 3);
    s_wifi_bar2 = make_signal_bar(5, 12, 10);
    s_wifi_bar3 = make_signal_bar(5, 18, 17);
    s_wifi_bar4 = make_signal_bar(5, 24, 24);

    s_wifi_badge = lv_label_create(wifi_wrap);
    lv_label_set_text(s_wifi_badge, LV_SYMBOL_CLOSE);
    lv_obj_set_style_text_color(s_wifi_badge, lv_palette_main(LV_PALETTE_RED), 0);
    lv_obj_align(s_wifi_badge, LV_ALIGN_BOTTOM_RIGHT, 2, 2);

    // ESP NOW icon (the actual Espressif ESP-NOW logo, white background
    // keyed to transparent), left of the Wi-Fi icon with a 16px gap between
    // their 32px boxes so both stay independently tappable rather than
    // crowding into one shared touch target. Hidden until poll_wifi_status
    // finds both Wi-Fi connected and ESP-NOW actually initialized.
    s_espnow_icon_wrap = lv_obj_create(top_bar);
    lv_obj_remove_style_all(s_espnow_icon_wrap);
    lv_obj_set_size(s_espnow_icon_wrap, 32, 32);
    lv_obj_align(s_espnow_icon_wrap, LV_ALIGN_RIGHT_MID, -48, 0);
    lv_obj_clear_flag(s_espnow_icon_wrap, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_espnow_icon_wrap, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *espnow_icon_img = lv_image_create(s_espnow_icon_wrap);
    lv_image_set_src(espnow_icon_img, &espnow_icon);
    lv_obj_center(espnow_icon_img);

    // s_wifi_was_connected defaults to false, matching the UI's initial
    // assumed-disconnected state (badge visible, ESP-NOW icon hidden) - so
    // the first tick's connected != s_wifi_was_connected check always fires
    // correctly, whether Wi-Fi is still connecting or already connected by
    // then (e.g. fast reconnect with cached credentials beating the first
    // 1000ms tick). Seeding this true instead would make a same-tick
    // "already connected" case look like no change, leaving the badge/icon
    // stuck wrong until a later real disconnect/reconnect edge.
    lv_timer_create(poll_wifi_status, 1000, nullptr);

    // 3s period (not 1s like Wi-Fi) since this issues a real HTTP request to
    // the Ultimate, unlike the cheap local WiFi.status() check above.
    lv_timer_create(poll_ultimate_status, 3000, nullptr);
}

void ui_shell_build_pool()
{
    s_drawer = lv_obj_create(lv_layer_top());
    lv_obj_add_flag(s_drawer, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(s_drawer, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_drawer, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_drawer, LV_OPA_90, 0);
    lv_obj_set_style_pad_all(s_drawer, 16, 0);
    lv_obj_clear_flag(s_drawer, LV_OBJ_FLAG_SCROLLABLE);

    // Back button in the upper-left corner, matching every other full-page
    // overlay in this app, instead of a "Close" button at the bottom.
    lv_obj_t *back_btn = lv_button_create(s_drawer);
    lv_obj_set_size(back_btn, 100, 56);
    lv_obj_align(back_btn, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_t *back_lbl = lv_label_create(back_btn);
    lv_label_set_text(back_lbl, "Back");
    lv_obj_set_style_text_font(back_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(back_lbl);
    lv_obj_add_event_cb(back_btn, on_drawer_close_clicked, LV_EVENT_CLICKED, nullptr);

    lv_obj_t *btn_wrap = lv_obj_create(s_drawer);
    lv_obj_remove_style_all(btn_wrap);
    lv_obj_set_width(btn_wrap, 440);
    lv_obj_set_height(btn_wrap, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(btn_wrap, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(btn_wrap, 10, 0);
    lv_obj_align(btn_wrap, LV_ALIGN_CENTER, 0, 0);

    make_drawer_btn(btn_wrap, "Wi-Fi", on_drawer_wifi_clicked);
    make_drawer_btn(btn_wrap, "Ultimate Host", on_drawer_ultimate_clicked);
    make_drawer_btn(btn_wrap, "Esp Now", on_drawer_espnow_clicked);
    make_drawer_btn(btn_wrap, "Setup", on_drawer_setup_clicked);
}

void ui_shell_set_status_override(const char *text)
{
    s_status_override_active = true;
    // Not the Home tab's own text, so it gets the smaller size too.
    lv_obj_set_style_text_font(s_ultimate_label, &lv_font_montserrat_24, 0);
    lv_label_set_text(s_ultimate_label, text);
}

void ui_shell_clear_status_override()
{
    s_status_override_active = false;
}

void ui_shell_notify_tab_changed(bool is_home_tab)
{
    s_home_tab_active = is_home_tab;

    // Largest font that fits the bar (34) only for Home's short "C64
    // Ultimate" label - the live product/IP/fw status on other tabs is a
    // much longer string, so it gets a smaller size to have room.
    lv_obj_set_style_text_font(s_ultimate_label, is_home_tab ? &lv_font_montserrat_34 : &lv_font_montserrat_24, 0);

    if (s_status_override_active)
        return;

    if (is_home_tab)
        lv_label_set_text(s_ultimate_label, "C64 Ultimate");
    // Switching away from Home: let the next poll_ultimate_status tick
    // (within 3s) pick the live status back up, rather than duplicating
    // that HTTP-call logic here just to update it immediately.
}
