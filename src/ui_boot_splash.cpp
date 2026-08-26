#include "ui_boot_splash.h"

#include <WiFi.h>

#include "generated/boot_logo.h"

namespace
{
    constexpr uint32_t kSplashDurationMs = 4500;

    lv_obj_t *s_overlay = nullptr;
    lv_obj_t *s_status_label = nullptr;
    uint32_t s_start_ms = 0;
    lv_timer_t *s_timer = nullptr;

    void poll_splash(lv_timer_t *)
    {
        if (WiFi.status() == WL_CONNECTED)
            lv_label_set_text(s_status_label, "Connected");
        else
            lv_label_set_text(s_status_label, "Connecting to Wi-Fi...");

        if (millis() - s_start_ms >= kSplashDurationMs)
        {
            lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
            lv_timer_delete(s_timer);
            s_timer = nullptr;
        }
    }
}

void ui_boot_splash_build_pool()
{
    s_overlay = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_overlay);
    lv_obj_set_size(s_overlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_overlay, LV_OPA_COVER, 0);
    lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_SCROLLABLE);

    // Logo is pre-stretched to exactly 800x480 at conversion time, and its
    // near-black background is keyed out to alpha=0, so it fills the panel
    // edge-to-edge and blends into this overlay's black background.
    lv_obj_t *logo = lv_image_create(s_overlay);
    lv_image_set_src(logo, &boot_logo);
    lv_obj_set_pos(logo, 0, 0);

    s_status_label = lv_label_create(s_overlay);
    lv_label_set_text(s_status_label, "Connecting to Wi-Fi...");
    lv_obj_set_style_text_color(s_status_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(s_status_label, &lv_font_montserrat_24, 0);
    lv_obj_set_style_bg_color(s_status_label, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_status_label, LV_OPA_70, 0);
    lv_obj_set_style_pad_all(s_status_label, 6, 0);
    lv_obj_align(s_status_label, LV_ALIGN_BOTTOM_MID, 0, -16);
}

void ui_boot_splash_start()
{
    s_start_ms = millis();
    s_timer = lv_timer_create(poll_splash, 150, nullptr);
}

void ui_boot_splash_hide()
{
    lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    if (s_timer != nullptr)
    {
        lv_timer_delete(s_timer);
        s_timer = nullptr;
    }
}
