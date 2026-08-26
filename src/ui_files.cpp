#include "ui_files.h"

#include <SD.h>

#include "app_state.h"
#include "ultimate_api.h"

namespace
{
    enum class ActionKind
    {
        None,
        MountA,
        MountB,
        RunPrg,
        LoadPrg,
        RunCrt,
        PlaySid,
    };

    // Creating brand-new LVGL widgets live (from a button click, a timer, etc.)
    // reliably hangs LVGL's render pass on this board - confirmed across three
    // independent cases (Home status list, Wi-Fi scan results, and originally
    // this screen's own dynamic directory listing). The fix used everywhere in
    // this app is the same: pre-allocate a fixed pool of widgets once at boot
    // (during the screen's own safe initial layout) and only mutate their
    // text/visibility afterwards - never create or delete widgets after boot.
    constexpr int kMaxFileRows = 20;
    // At most 2 actions apply to any single file type (e.g. "Mount A"/"Mount B").
    constexpr int kMaxActionButtons = 2;

    lv_obj_t *s_path_label = nullptr;
    lv_obj_t *s_list = nullptr;
    lv_obj_t *s_status_label = nullptr;

    lv_obj_t *s_row_btns[kMaxFileRows];
    lv_obj_t *s_row_lbls[kMaxFileRows];
    String s_row_paths[kMaxFileRows];

    lv_obj_t *s_action_overlay = nullptr;
    lv_obj_t *s_action_title = nullptr;
    lv_obj_t *s_action_btns[kMaxActionButtons];
    lv_obj_t *s_action_lbls[kMaxActionButtons];
    ActionKind s_action_btn_kind[kMaxActionButtons];
    String s_action_path;

    String s_current_path = "/";

    String get_ext_lower(const String &name)
    {
        int dot = name.lastIndexOf('.');
        if (dot < 0)
            return "";
        String ext = name.substring(dot + 1);
        ext.toLowerCase();
        return ext;
    }

    bool is_disk_image_ext(const String &ext)
    {
        return ext == "d64" || ext == "g64" || ext == "d71" || ext == "g71" || ext == "d81";
    }

    bool is_browsable_ext(const String &ext)
    {
        return is_disk_image_ext(ext) || ext == "prg" || ext == "crt" || ext == "sid";
    }

    String join_path(const String &base, const String &name)
    {
        if (name.startsWith("/"))
            return name;
        if (base == "/")
            return "/" + name;
        return base + "/" + name;
    }

    String basename_of(const String &path)
    {
        int slash = path.lastIndexOf('/');
        return slash >= 0 ? path.substring(slash + 1) : path;
    }

    void set_status(const String &text)
    {
        lv_label_set_text(s_status_label, text.c_str());
    }

    // Performs the REST call for `kind` against the SD file at `path`.
    void perform_file_action(ActionKind kind, const String &path)
    {
        if (!g_sd_ready)
        {
            set_status("SD card not ready");
            return;
        }

        File f = SD.open(path);
        if (!f)
        {
            set_status("Failed to open " + basename_of(path));
            return;
        }
        size_t size = f.size();
        String ext = get_ext_lower(path);
        bool ok = false;

        switch (kind)
        {
        case ActionKind::MountA:
            ok = ultimate_mount_image(g_config, "a", f, size, ext, "readwrite");
            break;
        case ActionKind::MountB:
            ok = ultimate_mount_image(g_config, "b", f, size, ext, "readwrite");
            break;
        case ActionKind::RunPrg:
            ok = ultimate_run_prg(g_config, f, size, /*runAfterLoad=*/true);
            break;
        case ActionKind::LoadPrg:
            ok = ultimate_run_prg(g_config, f, size, /*runAfterLoad=*/false);
            break;
        case ActionKind::RunCrt:
            ok = ultimate_run_crt(g_config, f, size);
            break;
        case ActionKind::PlaySid:
            ok = ultimate_sidplay(g_config, f, size, /*songNumber=*/0);
            break;
        case ActionKind::None:
            break;
        }
        f.close();

        set_status((ok ? "OK: " : "Failed: ") + basename_of(path));
    }

    void on_action_cancel_clicked(lv_event_t *)
    {
        lv_obj_add_flag(s_action_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    void on_action_btn_clicked(lv_event_t *e)
    {
        int idx = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
        set_status("Working...");
        lv_obj_add_flag(s_action_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_refr_now(nullptr);
        perform_file_action(s_action_btn_kind[idx], s_action_path);
    }

    // Shows the pre-built action overlay, configured for `path`'s file type.
    // Only mutates the pre-existing pool (text/visibility) - see notes above.
    void open_action_menu(const String &path)
    {
        s_action_path = path;
        String ext = get_ext_lower(path);
        lv_label_set_text(s_action_title, basename_of(path).c_str());

        int n = 0;
        if (is_disk_image_ext(ext))
        {
            lv_label_set_text(s_action_lbls[0], "Mount A");
            s_action_btn_kind[0] = ActionKind::MountA;
            lv_label_set_text(s_action_lbls[1], "Mount B");
            s_action_btn_kind[1] = ActionKind::MountB;
            n = 2;
        }
        else if (ext == "prg")
        {
            lv_label_set_text(s_action_lbls[0], "Run");
            s_action_btn_kind[0] = ActionKind::RunPrg;
            lv_label_set_text(s_action_lbls[1], "Load only");
            s_action_btn_kind[1] = ActionKind::LoadPrg;
            n = 2;
        }
        else if (ext == "crt")
        {
            lv_label_set_text(s_action_lbls[0], "Run");
            s_action_btn_kind[0] = ActionKind::RunCrt;
            n = 1;
        }
        else if (ext == "sid")
        {
            lv_label_set_text(s_action_lbls[0], "Play");
            s_action_btn_kind[0] = ActionKind::PlaySid;
            n = 1;
        }

        for (int i = 0; i < kMaxActionButtons; i++)
        {
            if (i < n)
                lv_obj_clear_flag(s_action_btns[i], LV_OBJ_FLAG_HIDDEN);
            else
                lv_obj_add_flag(s_action_btns[i], LV_OBJ_FLAG_HIDDEN);
        }

        lv_obj_clear_flag(s_action_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    void refresh_list();

    void on_row_clicked(lv_event_t *e)
    {
        int idx = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
        String full = s_row_paths[idx];
        if (full.endsWith("/"))
        {
            s_current_path = full.substring(0, full.length() - 1);
            if (s_current_path.length() == 0)
                s_current_path = "/";
            refresh_list();
        }
        else
        {
            open_action_menu(full);
        }
    }

    void on_up_clicked(lv_event_t *)
    {
        if (s_current_path == "/")
            return;
        int slash = s_current_path.lastIndexOf('/');
        s_current_path = (slash <= 0) ? "/" : s_current_path.substring(0, slash);
        refresh_list();
    }

    void on_refresh_clicked(lv_event_t *) { refresh_list(); }

    // Only mutates the pre-existing row pool (text/visibility) - never creates
    // or deletes list items. See kMaxFileRows comment above.
    void refresh_list()
    {
        lv_label_set_text(s_path_label, s_current_path.c_str());
        set_status("");

        int shown = 0;
        auto add_row = [&](const char *icon, const String &name, const String &fullPath)
        {
            if (shown >= kMaxFileRows)
                return;
            String text = String(icon) + " " + name;
            lv_label_set_text(s_row_lbls[shown], text.c_str());
            s_row_paths[shown] = fullPath;
            lv_obj_clear_flag(s_row_btns[shown], LV_OBJ_FLAG_HIDDEN);
            shown++;
        };

        if (!g_sd_ready)
        {
            add_row(LV_SYMBOL_WARNING, "SD card not mounted", "");
        }
        else
        {
            File dir = SD.open(s_current_path);
            if (!dir || !dir.isDirectory())
            {
                add_row(LV_SYMBOL_WARNING, "Cannot open directory", "");
            }
            else
            {
                File entry = dir.openNextFile();
                while (entry)
                {
                    String name = entry.name();
                    name = basename_of(name); // some cores return the full path in name()
                    if (!name.startsWith(".") && name.length() > 0)
                    {
                        String fullPath = join_path(s_current_path, name);
                        if (entry.isDirectory())
                        {
                            add_row(LV_SYMBOL_DIRECTORY, name, fullPath + "/");
                        }
                        else
                        {
                            String ext = get_ext_lower(name);
                            if (is_browsable_ext(ext))
                                add_row(LV_SYMBOL_FILE, name, fullPath);
                        }
                    }
                    entry.close();
                    entry = dir.openNextFile();
                }
                dir.close();
            }
        }

        for (int i = shown; i < kMaxFileRows; i++)
            lv_obj_add_flag(s_row_btns[i], LV_OBJ_FLAG_HIDDEN);
    }

    void build_row_pool()
    {
        for (int i = 0; i < kMaxFileRows; i++)
        {
            // Plain button + label, not an lv_list button: lv_list's
            // composite row widgets reliably hang this board's LVGL render
            // pass when shown/hidden after boot (confirmed via ui_home's
            // drive-status list). Plain widgets with the same show/hide
            // pattern are safe.
            lv_obj_t *btn = lv_button_create(s_list);
            lv_obj_set_width(btn, LV_PCT(100));
            lv_obj_t *lbl = lv_label_create(btn);
            lv_label_set_text(lbl, "");
            lv_obj_add_flag(btn, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_event_cb(btn, on_row_clicked, LV_EVENT_CLICKED,
                                 reinterpret_cast<void *>(static_cast<intptr_t>(i)));
            s_row_btns[i] = btn;
            s_row_lbls[i] = lbl;
        }
    }

    void build_action_overlay()
    {
        s_action_overlay = lv_obj_create(lv_layer_top());
        lv_obj_add_flag(s_action_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_size(s_action_overlay, LV_PCT(100), LV_PCT(100));
        lv_obj_set_style_bg_color(s_action_overlay, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(s_action_overlay, LV_OPA_80, 0);
        lv_obj_set_style_pad_all(s_action_overlay, 24, 0);
        lv_obj_set_flex_flow(s_action_overlay, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(s_action_overlay, 8, 0);
        lv_obj_set_flex_align(s_action_overlay, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        s_action_title = lv_label_create(s_action_overlay);
        lv_label_set_text(s_action_title, "");
        lv_obj_set_style_text_color(s_action_title, lv_color_white(), 0);

        for (int i = 0; i < kMaxActionButtons; i++)
        {
            lv_obj_t *btn = lv_button_create(s_action_overlay);
            lv_obj_set_width(btn, 200);
            lv_obj_t *lbl = lv_label_create(btn);
            lv_label_set_text(lbl, "");
            lv_obj_center(lbl);
            lv_obj_add_flag(btn, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_event_cb(btn, on_action_btn_clicked, LV_EVENT_CLICKED,
                                 reinterpret_cast<void *>(static_cast<intptr_t>(i)));
            s_action_btns[i] = btn;
            s_action_lbls[i] = lbl;
            s_action_btn_kind[i] = ActionKind::None;
        }

        lv_obj_t *cancel_btn = lv_button_create(s_action_overlay);
        lv_obj_set_width(cancel_btn, 200);
        lv_obj_t *cancel_lbl = lv_label_create(cancel_btn);
        lv_label_set_text(cancel_lbl, "Cancel");
        lv_obj_center(cancel_lbl);
        lv_obj_add_event_cb(cancel_btn, on_action_cancel_clicked, LV_EVENT_CLICKED, nullptr);
    }
}

void ui_files_create(lv_obj_t *parent)
{
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(parent, 8, 0);
    lv_obj_set_style_pad_row(parent, 8, 0);

    lv_obj_t *top_row = lv_obj_create(parent);
    lv_obj_remove_style_all(top_row);
    lv_obj_set_width(top_row, LV_PCT(100));
    lv_obj_set_height(top_row, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(top_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(top_row, 8, 0);
    lv_obj_set_flex_align(top_row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *up_btn = lv_button_create(top_row);
    lv_obj_t *up_lbl = lv_label_create(up_btn);
    lv_label_set_text(up_lbl, LV_SYMBOL_UP);
    lv_obj_add_event_cb(up_btn, on_up_clicked, LV_EVENT_CLICKED, nullptr);

    lv_obj_t *refresh_btn = lv_button_create(top_row);
    lv_obj_t *refresh_lbl = lv_label_create(refresh_btn);
    lv_label_set_text(refresh_lbl, LV_SYMBOL_REFRESH);
    lv_obj_add_event_cb(refresh_btn, on_refresh_clicked, LV_EVENT_CLICKED, nullptr);

    s_path_label = lv_label_create(top_row);
    lv_label_set_text(s_path_label, "/");
    lv_obj_set_flex_grow(s_path_label, 1);

    // Plain scrollable container, not lv_list - see build_row_pool() note.
    s_list = lv_obj_create(parent);
    lv_obj_remove_style_all(s_list);
    lv_obj_add_flag(s_list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(s_list, LV_DIR_VER);
    lv_obj_set_flex_flow(s_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_list, 4, 0);
    lv_obj_set_width(s_list, LV_PCT(100));
    lv_obj_set_flex_grow(s_list, 1);

    s_status_label = lv_label_create(parent);
    lv_label_set_text(s_status_label, "");

    s_current_path = "/";
}

void ui_files_build_pool()
{
    build_row_pool();
    build_action_overlay();
}

void ui_files_start()
{
    // Deferred to a one-shot timer rather than calling refresh_list()
    // synchronously here: mutating widget pools before the very first render
    // has ever happened reliably hung this board's LVGL render pass for
    // ui_home's status refresh - staying consistent with that fix here too.
    lv_timer_t *t = lv_timer_create([](lv_timer_t *) { refresh_list(); }, 10, nullptr);
    lv_timer_set_repeat_count(t, 1);
}
