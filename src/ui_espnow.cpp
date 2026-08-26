#include "ui_espnow.h"

#include <WiFi.h>

#include "app_state.h"
#include "espnow_state.h"

namespace
{
    lv_obj_t *s_overlay = nullptr;
    lv_obj_t *s_name_ta = nullptr;
    lv_obj_t *s_device_id_label = nullptr;
    lv_obj_t *s_mac_label = nullptr;
    lv_obj_t *s_channel_label = nullptr;
    lv_obj_t *s_status_label = nullptr;

    lv_obj_t *s_devices_empty_label = nullptr;
    lv_obj_t *s_device_rows[kMaxKnownDevices];

    bool s_page_visible = false;

    lv_obj_t *s_name_entry_overlay = nullptr;
    lv_obj_t *s_name_entry_ta = nullptr;
    lv_obj_t *s_name_entry_keyboard = nullptr;

    void on_back_clicked(lv_event_t *)
    {
        s_page_visible = false;
        lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    // Same dedicated full-page keyboard entry pattern as the Setup page's
    // CallSign field: tapping the on-page field opens this instead of a
    // small docked keyboard; Cancel discards, the keyboard's Enter key saves.
    void on_name_focused(lv_event_t *)
    {
        lv_textarea_set_text(s_name_entry_ta, g_config.espnow_friendly_name.c_str());
        lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_name_entry_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    void on_name_entry_cancel_clicked(lv_event_t *)
    {
        lv_obj_add_flag(s_name_entry_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    // Listens on the textarea, not the keyboard - the return-arrow key only
    // fires LV_EVENT_READY on the bound textarea, not the keyboard object.
    void on_name_entry_ready(lv_event_t *)
    {
        String name = lv_textarea_get_text(s_name_entry_ta);
        name.trim();
        if (name.length() == 0)
            name = "Ultimate - 01";
        // SM_DeviceIdentity.friendlyName is a fixed char[24] (23 chars+NUL).
        if (name.length() > 23)
            name = name.substring(0, 23);

        g_config.espnow_friendly_name = name;
        config_save(g_config);
        lv_textarea_set_text(s_name_ta, name.c_str());

        lv_obj_add_flag(s_name_entry_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    lv_obj_t *make_field_label(lv_obj_t *parent)
    {
        lv_obj_t *lbl = lv_label_create(parent);
        lv_label_set_text(lbl, "");
        lv_obj_set_style_text_color(lbl, lv_color_white(), 0);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_24, 0);
        lv_obj_set_width(lbl, LV_PCT(100));
        return lbl;
    }

    const char *device_type_name(uint8_t type)
    {
        switch (type)
        {
        case SM_DEVICE_C64_ULTIMATE_GATEWAY:
            return "C64 Ultimate Gateway";
        case SM_DEVICE_ANTENNA_ROTOR:
            return "Antenna Rotor";
        case SM_DEVICE_AUX_POWER_CONTROLLER:
            return "Aux Power Controller";
        case SM_DEVICE_SWR_METER:
            return "SWR Meter";
        case SM_DEVICE_WEATHER_STATION:
            return "Weather Station";
        case SM_DEVICE_MESHTASTIC_INTERFACE:
            return "Meshtastic Interface";
        case SM_DEVICE_STATUS_DISPLAY:
            return "Status Display";
        case SM_DEVICE_BUTTON_PANEL:
            return "Button Panel";
        default:
            return "Generic";
        }
    }

    void refresh_known_devices()
    {
        int count = espnow_known_device_count();

        if (count == 0)
        {
            lv_obj_clear_flag(s_devices_empty_label, LV_OBJ_FLAG_HIDDEN);
        }
        else
        {
            lv_obj_add_flag(s_devices_empty_label, LV_OBJ_FLAG_HIDDEN);
        }

        for (int i = 0; i < kMaxKnownDevices; i++)
        {
            if (i >= count)
            {
                lv_obj_add_flag(s_device_rows[i], LV_OBJ_FLAG_HIDDEN);
                continue;
            }

            const SM_KnownDevice *dev = espnow_known_device(i);
            uint32_t ageSec = (millis() - dev->lastSeenMs) / 1000;
            lv_label_set_text_fmt(s_device_rows[i], "%s (%s) - seen %us ago",
                                   dev->friendlyName, device_type_name(dev->deviceType), ageSec);
            lv_obj_clear_flag(s_device_rows[i], LV_OBJ_FLAG_HIDDEN);
        }
    }

    // Keeps "seen Ns ago" ages current and picks up newly-discovered
    // devices while the page is actually open, without polling for no
    // reason while it's hidden.
    void poll_refresh(lv_timer_t *)
    {
        if (s_page_visible)
            refresh_known_devices();
    }
}

void ui_espnow_build_pool()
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
    // as every other page header in this app: the title needs to sit
    // dead-center regardless of the (left-aligned) Back button's width.
    lv_obj_t *header = lv_obj_create(s_overlay);
    lv_obj_remove_style_all(header);
    lv_obj_set_width(header, LV_PCT(100));
    lv_obj_set_height(header, 56);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *back_btn = lv_button_create(header);
    lv_obj_set_size(back_btn, 100, 56);
    lv_obj_align(back_btn, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *back_lbl = lv_label_create(back_btn);
    lv_label_set_text(back_lbl, "Back");
    lv_obj_set_style_text_font(back_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(back_lbl);
    lv_obj_add_event_cb(back_btn, on_back_clicked, LV_EVENT_CLICKED, nullptr);

    lv_obj_t *title = lv_label_create(header);
    lv_label_set_text(title, "ESP NOW");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, 0);

    lv_obj_t *name_row = lv_obj_create(s_overlay);
    lv_obj_remove_style_all(name_row);
    lv_obj_set_width(name_row, LV_PCT(100));
    lv_obj_set_height(name_row, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(name_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(name_row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(name_row, 10, 0);

    lv_obj_t *name_lbl = lv_label_create(name_row);
    lv_label_set_text(name_lbl, "Name:");
    lv_obj_set_style_text_color(name_lbl, lv_color_white(), 0);
    lv_obj_set_style_text_font(name_lbl, &lv_font_montserrat_24, 0);

    s_name_ta = lv_textarea_create(name_row);
    lv_obj_set_flex_grow(s_name_ta, 1);
    lv_textarea_set_one_line(s_name_ta, true);
    lv_obj_set_style_text_font(s_name_ta, &lv_font_montserrat_24, 0);
    lv_obj_add_event_cb(s_name_ta, on_name_focused, LV_EVENT_FOCUSED, nullptr);

    s_device_id_label = make_field_label(s_overlay);
    s_mac_label = make_field_label(s_overlay);
    s_channel_label = make_field_label(s_overlay);

    s_status_label = lv_label_create(s_overlay);
    lv_label_set_text(s_status_label, "Broadcasting a heartbeat every 10s and listening for other ShackMate devices.");
    lv_obj_set_style_text_color(s_status_label, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_set_style_text_font(s_status_label, &lv_font_montserrat_18, 0);
    lv_obj_set_width(s_status_label, LV_PCT(100));

    lv_obj_t *devices_title = lv_label_create(s_overlay);
    lv_label_set_text(devices_title, "Known Devices");
    lv_obj_set_style_text_color(devices_title, lv_color_white(), 0);
    lv_obj_set_style_text_font(devices_title, &lv_font_montserrat_24, 0);

    lv_obj_t *devices_wrap = lv_obj_create(s_overlay);
    lv_obj_remove_style_all(devices_wrap);
    lv_obj_add_flag(devices_wrap, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(devices_wrap, LV_DIR_VER);
    lv_obj_set_flex_flow(devices_wrap, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(devices_wrap, 4, 0);
    lv_obj_set_width(devices_wrap, LV_PCT(100));
    lv_obj_set_flex_grow(devices_wrap, 1);

    s_devices_empty_label = lv_label_create(devices_wrap);
    lv_label_set_text(s_devices_empty_label, "No devices discovered yet");
    lv_obj_set_style_text_color(s_devices_empty_label, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_set_style_text_font(s_devices_empty_label, &lv_font_montserrat_18, 0);

    for (int i = 0; i < kMaxKnownDevices; i++)
    {
        lv_obj_t *row = lv_label_create(devices_wrap);
        lv_label_set_text(row, "");
        lv_obj_set_style_text_color(row, lv_color_white(), 0);
        lv_obj_set_style_text_font(row, &lv_font_montserrat_18, 0);
        lv_obj_set_width(row, LV_PCT(100));
        lv_obj_add_flag(row, LV_OBJ_FLAG_HIDDEN);
        s_device_rows[i] = row;
    }

    lv_timer_create(poll_refresh, 2000, nullptr);

    // Dedicated full-page keyboard entry screen for the Name field.
    s_name_entry_overlay = lv_obj_create(lv_layer_top());
    lv_obj_add_flag(s_name_entry_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(s_name_entry_overlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_name_entry_overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_name_entry_overlay, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(s_name_entry_overlay, 16, 0);
    lv_obj_set_flex_flow(s_name_entry_overlay, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_name_entry_overlay, 12, 0);
    lv_obj_clear_flag(s_name_entry_overlay, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *name_entry_header = lv_obj_create(s_name_entry_overlay);
    lv_obj_remove_style_all(name_entry_header);
    lv_obj_set_width(name_entry_header, LV_PCT(100));
    lv_obj_set_height(name_entry_header, 56);
    lv_obj_clear_flag(name_entry_header, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *name_cancel_btn = lv_button_create(name_entry_header);
    lv_obj_set_size(name_cancel_btn, 120, 56);
    lv_obj_align(name_cancel_btn, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *name_cancel_lbl = lv_label_create(name_cancel_btn);
    lv_label_set_text(name_cancel_lbl, "Cancel");
    lv_obj_set_style_text_font(name_cancel_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(name_cancel_lbl);
    lv_obj_add_event_cb(name_cancel_btn, on_name_entry_cancel_clicked, LV_EVENT_CLICKED, nullptr);

    lv_obj_t *name_entry_title = lv_label_create(name_entry_header);
    lv_label_set_text(name_entry_title, "Enter Name");
    lv_obj_set_style_text_color(name_entry_title, lv_color_white(), 0);
    lv_obj_set_style_text_font(name_entry_title, &lv_font_montserrat_28, 0);
    lv_obj_align(name_entry_title, LV_ALIGN_CENTER, 0, 0);

    s_name_entry_ta = lv_textarea_create(s_name_entry_overlay);
    lv_obj_set_width(s_name_entry_ta, LV_PCT(100));
    lv_textarea_set_one_line(s_name_entry_ta, true);
    lv_obj_set_style_text_font(s_name_entry_ta, &lv_font_montserrat_28, 0);

    // Alphanumeric (letters + a numbers row via the keyboard's own "123"
    // toggle key) - same mode as the Setup page's CallSign field.
    s_name_entry_keyboard = lv_keyboard_create(s_name_entry_overlay);
    lv_keyboard_set_mode(s_name_entry_keyboard, LV_KEYBOARD_MODE_TEXT_UPPER);
    lv_keyboard_set_textarea(s_name_entry_keyboard, s_name_entry_ta);
    lv_obj_set_flex_grow(s_name_entry_keyboard, 1);
    lv_obj_add_event_cb(s_name_entry_ta, on_name_entry_ready, LV_EVENT_READY, nullptr);
}

void ui_espnow_show()
{
    s_page_visible = true;
    lv_textarea_set_text(s_name_ta, g_config.espnow_friendly_name.c_str());
    lv_obj_add_flag(s_name_entry_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text_fmt(s_device_id_label, "Device ID: 0x%08X", espnow_local_device_id());
    lv_label_set_text_fmt(s_mac_label, "MAC Address: %s", WiFi.macAddress().c_str());

    if (WiFi.status() == WL_CONNECTED)
        lv_label_set_text_fmt(s_channel_label, "Channel: %d", WiFi.channel());
    else
        lv_label_set_text(s_channel_label, "Channel: - (connect to Wi-Fi first)");

    refresh_known_devices();

    lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
}
