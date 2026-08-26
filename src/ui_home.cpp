#include "ui_home.h"

#include <WiFi.h>

#include "app_state.h"

namespace
{
    lv_obj_t *s_wifi_label = nullptr;

    void refresh_status(lv_timer_t *)
    {
        if (WiFi.status() == WL_CONNECTED)
            lv_label_set_text_fmt(s_wifi_label, "Wi-Fi: connected (%s, %s)",
                                   g_config.wifi_ssid.c_str(), WiFi.localIP().toString().c_str());
        else
            lv_label_set_text(s_wifi_label, "Wi-Fi: disconnected");
    }
}

void ui_home_create(lv_obj_t *parent)
{
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(parent, 8, 0);
    lv_obj_set_style_pad_row(parent, 8, 0);
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    s_wifi_label = lv_label_create(parent);
    lv_obj_set_width(s_wifi_label, LV_PCT(100));
    lv_label_set_text(s_wifi_label, "Wi-Fi: -");
}

void ui_home_start()
{
    // Deliberately not calling refresh_status() synchronously here - this
    // board's LVGL render pipeline is fragile around the very first render
    // (see the pre-allocated-pool notes in ui_ultimate64.cpp). Let the
    // timer's first tick (3s in, well after boot's first successful render)
    // do the initial update instead.
    lv_timer_create(refresh_status, 3000, nullptr);
}
