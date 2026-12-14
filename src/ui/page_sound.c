#include "zvp_ui_internal.h"
#include <stdio.h>
#include <string.h>

typedef struct zvp_sound_ui_ctx {
    lv_obj_t *btn_shutter_enable;
    lv_obj_t *badge_shutter_enable;
    lv_obj_t *lbl_shutter_badge;
    lv_obj_t *lbl_shutter_status;
    lv_obj_t *btn_mini_enable;
    lv_obj_t *badge_mini_enable;
    lv_obj_t *lbl_mini_badge;
    lv_obj_t *btn_sound_card;
    lv_obj_t *btn_sound_prev;
    lv_obj_t *btn_sound_next;
    lv_obj_t *lbl_sound_name;
    lv_obj_t *lbl_sound_src;
    lv_obj_t *btn_sound_test;
    lv_obj_t *lbl_sound_test;
} zvp_sound_ui_ctx_t;

static zvp_sound_ui_ctx_t s_snd;

static void trigger_shutter_sound_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    rt->shutter_sound_enabled = !rt->shutter_sound_enabled;
    if (rt->shutter_sound_enabled) {
        (void)zvp_sound_prepare_current(&rt->sound);
    }
    zvp_runtime_save_prefs();
    zvp_logf("ui shutter sound -> %d src=%s",
             rt->shutter_sound_enabled ? 1 : 0, src ? src : "?");
    zvp_ui_refresh(&rt->ui);
    zvp_ui_sync_overlay(&rt->ui);
}

static void trigger_mini_widget_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    rt->mini_widget_enabled = !rt->mini_widget_enabled;
    zvp_runtime_save_prefs();
    zvp_logf("ui mini widget -> %d src=%s",
             rt->mini_widget_enabled ? 1 : 0, src ? src : "?");
    zvp_ui_refresh(&rt->ui);
    zvp_ui_sync_overlay(&rt->ui);
}

void zvp_ui_sound_trigger_step(zvp_runtime_t *rt, int delta, const char *src)
{
    if (!rt) return;
    if (delta < 0) {
        zvp_sound_prev(&rt->sound);
    } else {
        zvp_sound_next(&rt->sound);
    }
    zvp_runtime_save_prefs();
    zvp_logf("ui sound select -> idx=%u name=%s rc=%d src=%s",
             (unsigned)rt->sound.selected_idx, rt->sound.selected_name,
             (int)rt->sound.last_error, src ? src : "?");
    zvp_ui_refresh(&rt->ui);
}

void zvp_ui_sound_trigger_play(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    bool ok = zvp_sound_play(&rt->sound, zvp_monotonic_ms());
    zvp_logf("ui sound play -> ok=%d slot=0x%02x bytes=%u cnt=%u err=%d src=%s",
             ok ? 1 : 0, (unsigned)rt->sound.active_slot,
             (unsigned)rt->sound.last_f0_bytes,
             (unsigned)rt->sound.play_count,
             (int)rt->sound.last_error,
             src ? src : "?");
    zvp_ui_refresh(&rt->ui);
}

static void on_shutter_focus_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
}

static void on_shutter_badge_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_snd.btn_shutter_enable);
    trigger_shutter_sound_toggle(rt, "touch_badge");
}

static void on_mini_focus_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
}

static void on_mini_badge_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_snd.btn_mini_enable);
    trigger_mini_widget_toggle(rt, "touch_badge");
}

static void on_sound_prev_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_snd.btn_sound_prev);
    zvp_ui_sound_trigger_step(rt, -1, "touch_menu");
}

static void on_sound_next_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_snd.btn_sound_next);
    zvp_ui_sound_trigger_step(rt, 1, "touch_menu");
}

static void on_sound_test_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_snd.btn_sound_test);
    zvp_ui_sound_trigger_play(rt, "touch_menu");
}

static void sound_build(zvp_ui_t *ui, lv_obj_t *page)
{
    (void)ui;
    memset(&s_snd, 0, sizeof(s_snd));

    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(page, 10, 0);

    /* 1. 自定义快门音总开关 (430x88) */
    s_snd.btn_shutter_enable = zvp_ui_create_click_card(page, 430, 88);
    lv_obj_set_flex_flow(s_snd.btn_shutter_enable, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_snd.btn_shutter_enable, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(s_snd.btn_shutter_enable, on_shutter_focus_clicked, LV_EVENT_CLICKED, NULL);

    lv_obj_t *sh_txt = lv_obj_create(s_snd.btn_shutter_enable);
    lv_obj_remove_style_all(sh_txt);
    lv_obj_set_size(sh_txt, 274, 64);
    lv_obj_set_flex_flow(sh_txt, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(sh_txt, 4, 0);
    lv_obj_clear_flag(sh_txt, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(sh_txt, LV_OBJ_FLAG_SCROLLABLE);
    zvp_ui_make_label(sh_txt, ZVP_TR("自定义快门音", "Shutter Sound", "Âm màn trập"), &zvp_font_zh24, ZVP_COLOR_WHITE);
    s_snd.lbl_shutter_status = zvp_ui_make_label(sh_txt, ZVP_TR("已关闭", "OFF", "Tắt"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);

    s_snd.badge_shutter_enable = zvp_ui_make_state_badge(s_snd.btn_shutter_enable, 114, 52, ZVP_TR("已关闭", "OFF", "Tắt"), &s_snd.lbl_shutter_badge);
    lv_obj_add_flag(s_snd.badge_shutter_enable, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_snd.badge_shutter_enable, on_shutter_badge_clicked, LV_EVENT_CLICKED, NULL);

    /* 2. 左上角小悬浮窗开关 (430x80) */
    s_snd.btn_mini_enable = zvp_ui_create_click_card(page, 430, 80);
    lv_obj_set_flex_flow(s_snd.btn_mini_enable, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_snd.btn_mini_enable, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(s_snd.btn_mini_enable, on_mini_focus_clicked, LV_EVENT_CLICKED, NULL);
    zvp_ui_make_label(s_snd.btn_mini_enable, ZVP_TR("拍摄界面小悬浮窗", "Live View Mini Bar", "Thanh âm khi chụp"), &zvp_font_zh24, ZVP_COLOR_WHITE);

    s_snd.badge_mini_enable = zvp_ui_make_state_badge(s_snd.btn_mini_enable, 114, 50, ZVP_TR("已关闭", "OFF", "Tắt"), &s_snd.lbl_mini_badge);
    lv_obj_add_flag(s_snd.badge_mini_enable, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_snd.badge_mini_enable, on_mini_badge_clicked, LV_EVENT_CLICKED, NULL);

    /* 3. 快门音频选择卡片 (430x154) */
    s_snd.btn_sound_card = zvp_ui_create_card(page, 430, 154);
    lv_obj_set_flex_flow(s_snd.btn_sound_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_snd.btn_sound_card, 8, 0);

    zvp_ui_make_label(s_snd.btn_sound_card, ZVP_TR("快门音频选择", "Select Sound", "Chọn âm"), &zvp_font_zh24, ZVP_COLOR_WHITE);
    s_snd.lbl_sound_src = zvp_ui_make_label(s_snd.btn_sound_card,
                                            ZVP_TR("内置预设 · SD卡目录: PRIVATE/M4ROOT/GENERAL/SOUNDS",
                                                   "Built-in · SD: PRIVATE/M4ROOT/GENERAL/SOUNDS", "Có sẵn · SD: PRIVATE/M4ROOT/GENERAL/SOUNDS"),
                                            &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);

    lv_obj_t *sel_row = lv_obj_create(s_snd.btn_sound_card);
    lv_obj_remove_style_all(sel_row);
    lv_obj_set_size(sel_row, 400, 60);
    lv_obj_set_flex_flow(sel_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(sel_row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(sel_row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(sel_row, LV_OBJ_FLAG_SCROLLABLE);

    s_snd.btn_sound_prev = lv_button_create(sel_row);
    lv_obj_set_size(s_snd.btn_sound_prev, 62, 54);
    zvp_ui_style_mono_btn(s_snd.btn_sound_prev);
    lv_obj_add_event_cb(s_snd.btn_sound_prev, on_sound_prev_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lbl_prev = zvp_ui_make_label(s_snd.btn_sound_prev, "<", &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_center(lbl_prev);

    s_snd.lbl_sound_name = zvp_ui_make_label(sel_row, ZVP_TR("内置: 苏哈", "Built-in: Suha", "Có sẵn: Suha"), &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_set_width(s_snd.lbl_sound_name, 260);
    lv_label_set_long_mode(s_snd.lbl_sound_name, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(s_snd.lbl_sound_name, LV_TEXT_ALIGN_CENTER, 0);

    s_snd.btn_sound_next = lv_button_create(sel_row);
    lv_obj_set_size(s_snd.btn_sound_next, 62, 54);
    zvp_ui_style_mono_btn(s_snd.btn_sound_next);
    lv_obj_add_event_cb(s_snd.btn_sound_next, on_sound_next_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lbl_next = zvp_ui_make_label(s_snd.btn_sound_next, ">", &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_center(lbl_next);

    /* 4. 试听播放大按钮 (430x88) */
    s_snd.btn_sound_test = zvp_ui_create_click_card(page, 430, 88);
    lv_obj_set_flex_flow(s_snd.btn_sound_test, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(s_snd.btn_sound_test, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(s_snd.btn_sound_test, 4, 0);
    lv_obj_add_event_cb(s_snd.btn_sound_test, on_sound_test_clicked, LV_EVENT_CLICKED, NULL);
    zvp_ui_make_label(s_snd.btn_sound_test, ZVP_TR("试听当前快门音", "Preview Sound", "Nghe thử"), &zvp_font_zh24, ZVP_COLOR_WHITE);
    s_snd.lbl_sound_test = zvp_ui_make_label(s_snd.btn_sound_test, ZVP_TR("点击或按 OK 立即播放", "Tap or press OK to play", "Chạm hoặc nhấn OK để nghe"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
}

static lv_obj_t *sound_initial_focus(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)ui;
    (void)rt;
    return s_snd.btn_shutter_enable;
}

static void sound_on_enter(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    if (rt && rt->sound.count <= 2u) {
        zvp_sound_scan(&rt->sound);
        zvp_ui_refresh(ui);
    }
}

static bool sound_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    lv_obj_t *cur = ui->focused_obj;
    if (cur == s_snd.btn_shutter_enable) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_CUSTOM_SHUTTER]);
        } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_snd.btn_mini_enable);
        } else if (act_mask & ZVP_ACT_DIAL_PREV) {
            zvp_ui_set_focus_obj(ui, s_snd.btn_sound_test);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_shutter_sound_toggle(rt, "key");
        }
        return true;
    }
    if (cur == s_snd.btn_mini_enable) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_CUSTOM_SHUTTER]);
        } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_snd.btn_shutter_enable);
        } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_snd.btn_sound_prev);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_mini_widget_toggle(rt, "key");
        }
        return true;
    }
    if (cur == s_snd.btn_sound_prev) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_CUSTOM_SHUTTER]);
        } else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_snd.btn_sound_next);
        } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_snd.btn_mini_enable);
        } else if (act_mask & ZVP_ACT_NAV_DOWN) {
            zvp_ui_set_focus_obj(ui, s_snd.btn_sound_test);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            zvp_ui_sound_trigger_step(rt, -1, "key");
        }
        return true;
    }
    if (cur == s_snd.btn_sound_next) {
        if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_snd.btn_sound_prev);
        } else if (act_mask & ZVP_ACT_NAV_UP) {
            zvp_ui_set_focus_obj(ui, s_snd.btn_mini_enable);
        } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_snd.btn_sound_test);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            zvp_ui_sound_trigger_step(rt, 1, "key");
        }
        return true;
    }
    if (cur == s_snd.btn_sound_test) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_CUSTOM_SHUTTER]);
        } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_snd.btn_sound_next);
        } else if (act_mask & ZVP_ACT_DIAL_NEXT) {
            zvp_ui_set_focus_obj(ui, s_snd.btn_shutter_enable);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            zvp_ui_sound_trigger_play(rt, "key");
        }
        return true;
    }

    zvp_ui_set_focus_obj(ui, s_snd.btn_shutter_enable);
    return true;
}

static void sound_refresh(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)ui;
    if (!s_snd.btn_shutter_enable) return;

    zvp_ui_set_badge_checked(s_snd.badge_shutter_enable, s_snd.lbl_shutter_badge,
                             rt->shutter_sound_enabled, rt->shutter_sound_enabled ? ZVP_TR("已开启", "ON", "Bật") : ZVP_TR("已关闭", "OFF", "Tắt"));
    zvp_ui_set_label_if_changed(s_snd.lbl_shutter_status,
                                rt->shutter_sound_enabled
                                    ? ZVP_TR("快门按下自动播放", "Auto play on shutter", "Phát âm khi bấm chụp")
                                    : ZVP_TR("已关闭 (点击或OK开启)", "OFF (Tap or OK to enable)", "Tắt (chạm hoặc nhấn OK để bật)"));
    zvp_ui_set_badge_checked(s_snd.badge_mini_enable, s_snd.lbl_mini_badge,
                             rt->mini_widget_enabled, rt->mini_widget_enabled ? ZVP_TR("已开启", "ON", "Bật") : ZVP_TR("已关闭", "OFF", "Tắt"));

    const char *cur_snd = rt->sound.selected_name[0] ? rt->sound.selected_name : ZVP_TR("内置: 苏哈", "Built-in: Suha", "Có sẵn: Suha");
    zvp_ui_set_label_if_changed(s_snd.lbl_sound_name, cur_snd);
    if (rt->sound.last_source_label[0]) {
        zvp_ui_set_label_if_changed(s_snd.lbl_sound_src, rt->sound.last_source_label);
    }

    char test_buf[96];
    if (rt->sound.last_error != 0) {
        snprintf(test_buf, sizeof(test_buf), ZVP_TR("转换失败 err=%d (请检查16bit PCM WAV)", "Convert err=%d (Need 16bit PCM WAV)", "Lỗi đổi âm %d (cần WAV PCM 16-bit)"), (int)rt->sound.last_error);
    } else if (rt->sound.play_count > 0u) {
        snprintf(test_buf, sizeof(test_buf), ZVP_TR("已播放 %u 次 (%uB F0)", "Played %ux (%uB F0)", "Đã phát %u lần (%uB F0)"),
                 (unsigned)rt->sound.play_count, (unsigned)rt->sound.last_f0_bytes);
    } else {
        snprintf(test_buf, sizeof(test_buf), "%s", ZVP_TR("目录: PRIVATE/M4ROOT/GENERAL/SOUNDS", "Dir: PRIVATE/M4ROOT/GENERAL/SOUNDS", "Thư mục: PRIVATE/M4ROOT/GENERAL/SOUNDS"));
    }
    zvp_ui_set_label_if_changed(s_snd.lbl_sound_test, test_buf);
}

const zvp_ui_page_ops_t g_zvp_ui_page_sound = {
    .build             = sound_build,
    .build_layers      = NULL,
    .get_initial_focus = sound_initial_focus,
    .on_enter          = sound_on_enter,
    .handle_modal_key  = NULL,
    .on_key            = sound_on_key,
    .refresh           = sound_refresh,
    .sync_overlay      = NULL
};
