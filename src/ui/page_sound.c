#include "zvp_ui_internal.h"
#if ZVP_FEAT_FOCUS_BRACKET
#include "zvp_focus_bracket.h"
#endif

typedef enum {
    ZVP_TOOL_SUB_BENTO = 0,
#if ZVP_FEAT_FOCUS_BRACKET
    ZVP_TOOL_SUB_FB_CFG,
#endif
#if ZVP_FEAT_FILM_BRACKET
    ZVP_TOOL_SUB_FBRK_CFG,
#endif
} zvp_tool_sub_t;

typedef struct zvp_tools_ui_ctx {
    zvp_tool_sub_t submode;
    lv_obj_t      *bento_box;

#if ZVP_FEAT_FOCUS_BRACKET
    lv_obj_t *card_fb;
    lv_obj_t *badge_fb;
    lv_obj_t *lbl_fb_badge;
    lv_obj_t *lbl_fb_desc;
    lv_obj_t *btn_fb_start;
    lv_obj_t *lbl_fb_start;
    lv_obj_t *btn_fb_cfg;
    lv_obj_t *sub_fb;
#endif

#if ZVP_FEAT_FILM_BRACKET
    lv_obj_t *card_fbrk;
    lv_obj_t *badge_fbrk;
    lv_obj_t *lbl_fbrk_badge;
    lv_obj_t *lbl_fbrk_desc;
    lv_obj_t *btn_fbrk_arm;
    lv_obj_t *lbl_fbrk_arm;
    lv_obj_t *btn_fbrk_cfg;
    lv_obj_t *sub_fbrk;
#endif

    lv_obj_t *card_sound;
    lv_obj_t *btn_snd_enable;
    lv_obj_t *lbl_snd_enable;
    lv_obj_t *btn_mini_enable;
    lv_obj_t *lbl_mini_enable;
    lv_obj_t *btn_snd_prev;
    lv_obj_t *lbl_snd_name;
    lv_obj_t *btn_snd_next;
    lv_obj_t *btn_snd_test;
    lv_obj_t *lbl_snd_status;
} zvp_tools_ui_ctx_t;

static zvp_tools_ui_ctx_t s_tools;

/* ============================================================================
 * 对外导出接口（供左上角快门音浮窗 overlay_mini_shutter.c 调用）
 * ========================================================================== */

void zvp_ui_sound_trigger_step(int delta, const char *src)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    if (delta < 0) {
        zvp_sound_prev(&rt->sound);
    } else {
        zvp_sound_next(&rt->sound);
    }
    if (rt->shutter_sound_enabled) {
        (void)zvp_sound_prepare_current(&rt->sound);
    }
    zvp_runtime_save_prefs();
    zvp_logf("ui sound_step(%s) -> %s", src ? src : "?",
             rt->sound.selected_name[0] ? rt->sound.selected_name : "default");
    zvp_ui_refresh(&rt->ui);
}

void zvp_ui_sound_trigger_play(const char *src)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    bool ok = zvp_sound_play(&rt->sound, zvp_monotonic_ms());
    zvp_logf("ui sound_play(%s) -> ok=%d name=%s err=%d",
             src ? src : "?", ok ? 1 : 0,
             rt->sound.selected_name[0] ? rt->sound.selected_name : "default",
             (int)rt->sound.last_error);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_shutter_sound_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    rt->shutter_sound_enabled = !rt->shutter_sound_enabled;
    if (rt->shutter_sound_enabled) {
        (void)zvp_sound_prepare_current(&rt->sound);
    }
    zvp_runtime_save_prefs();
    zvp_logf("ui shutter_sound -> %d src=%s", rt->shutter_sound_enabled ? 1 : 0, src ? src : "?");
    zvp_ui_refresh(&rt->ui);
}

static void trigger_mini_widget_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    rt->mini_widget_enabled = !rt->mini_widget_enabled;
    zvp_runtime_save_prefs();
    zvp_logf("ui mini_widget -> %d src=%s", rt->mini_widget_enabled ? 1 : 0, src ? src : "?");
    zvp_ui_refresh(&rt->ui);
}

/* ============================================================================
 * 子页切换与点击回调
 * ========================================================================== */

static void tools_enter_subpage(zvp_ui_t *ui, zvp_tool_sub_t sub)
{
    s_tools.submode = sub;
    bool in_sub = (sub != ZVP_TOOL_SUB_BENTO);
    if (s_tools.bento_box) {
        if (in_sub) lv_obj_add_flag(s_tools.bento_box, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_clear_flag(s_tools.bento_box, LV_OBJ_FLAG_HIDDEN);
    }
#if ZVP_FEAT_FOCUS_BRACKET
    if (s_tools.sub_fb) {
        if (sub == ZVP_TOOL_SUB_FB_CFG) lv_obj_clear_flag(s_tools.sub_fb, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_tools.sub_fb, LV_OBJ_FLAG_HIDDEN);
    }
#endif
#if ZVP_FEAT_FILM_BRACKET
    if (s_tools.sub_fbrk) {
        if (sub == ZVP_TOOL_SUB_FBRK_CFG) lv_obj_clear_flag(s_tools.sub_fbrk, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_tools.sub_fbrk, LV_OBJ_FLAG_HIDDEN);
    }
#endif
    zvp_ui_shell_set_submode(ui, in_sub);
    zvp_ui_refresh(ui);

    if (in_sub) {
#if ZVP_FEAT_FOCUS_BRACKET && ZVP_FEAT_FILM_BRACKET
        if (sub == ZVP_TOOL_SUB_FBRK_CFG) {
            zvp_ui_set_focus_obj(ui, zvp_ui_fbrk_subpage_initial_focus());
        } else {
            zvp_ui_set_focus_obj(ui, zvp_ui_fb_subpage_initial_focus());
        }
#elif ZVP_FEAT_FOCUS_BRACKET
        zvp_ui_set_focus_obj(ui, zvp_ui_fb_subpage_initial_focus());
#elif ZVP_FEAT_FILM_BRACKET
        zvp_ui_set_focus_obj(ui, zvp_ui_fbrk_subpage_initial_focus());
#endif
    } else {
#if ZVP_FEAT_FOCUS_BRACKET
        zvp_ui_set_focus_obj(ui, s_tools.btn_fb_cfg ? s_tools.btn_fb_cfg : s_tools.btn_snd_enable);
#elif ZVP_FEAT_FILM_BRACKET
        zvp_ui_set_focus_obj(ui, s_tools.btn_fbrk_cfg ? s_tools.btn_fbrk_cfg : s_tools.btn_snd_enable);
#else
        zvp_ui_set_focus_obj(ui, s_tools.btn_snd_enable);
#endif
    }
}

#if ZVP_FEAT_FOCUS_BRACKET || ZVP_FEAT_FILM_BRACKET
static void tools_exit_to_bento(zvp_ui_t *ui)
{
    tools_enter_subpage(ui, ZVP_TOOL_SUB_BENTO);
}
#endif

#if ZVP_FEAT_FOCUS_BRACKET
static void on_fb_start_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    uint64_t now = zvp_monotonic_ms();
    if (zvp_fb_is_running(&rt->fb)) {
        (void)zvp_fb_stop(&rt->fb, false, ZVP_FB_ERR_NONE);
        zvp_ui_refresh(&rt->ui);
        zvp_ui_sync_overlay(&rt->ui);
    } else {
        zvp_fb_ack_finished(&rt->fb);
        (void)zvp_fb_start(&rt->fb, now);
        if (zvp_fb_is_running(&rt->fb)) {
            rt->input.menu_visible = false;
            zvp_ui_set_visible(&rt->ui, false);
        } else {
            zvp_ui_refresh(&rt->ui);
        }
    }
}

static void on_fb_cfg_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) tools_enter_subpage(&rt->ui, ZVP_TOOL_SUB_FB_CFG);
}
#endif

#if ZVP_FEAT_FILM_BRACKET
static void on_fbrk_arm_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_fbrk_toggle_arm(rt, "touch_tile");
}

static void on_fbrk_cfg_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) tools_enter_subpage(&rt->ui, ZVP_TOOL_SUB_FBRK_CFG);
}
#endif

static void on_snd_enable_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) {
        zvp_ui_set_focus_obj(&rt->ui, s_tools.btn_snd_enable);
        trigger_shutter_sound_toggle(rt, "touch");
    }
}

static void on_mini_enable_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) {
        zvp_ui_set_focus_obj(&rt->ui, s_tools.btn_mini_enable);
        trigger_mini_widget_toggle(rt, "touch");
    }
}

static void on_snd_prev_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) {
        zvp_ui_set_focus_obj(&rt->ui, s_tools.btn_snd_prev);
        zvp_ui_sound_trigger_step(-1, "touch_menu");
    }
}

static void on_snd_next_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) {
        zvp_ui_set_focus_obj(&rt->ui, s_tools.btn_snd_next);
        zvp_ui_sound_trigger_step(1, "touch_menu");
    }
}

static void on_snd_test_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) {
        zvp_ui_set_focus_obj(&rt->ui, s_tools.btn_snd_test);
        zvp_ui_sound_trigger_play("touch_menu");
    }
}

static void tools_build(zvp_ui_t *ui, lv_obj_t *page)
{
    (void)ui;
    memset(&s_tools, 0, sizeof(s_tools));
    s_tools.submode = ZVP_TOOL_SUB_BENTO;

    s_tools.bento_box = lv_obj_create(page);
    lv_obj_set_pos(s_tools.bento_box, 0, 0);
    lv_obj_set_size(s_tools.bento_box, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(s_tools.bento_box, 0, 0);
    lv_obj_set_style_border_width(s_tools.bento_box, 0, 0);
    lv_obj_set_style_pad_all(s_tools.bento_box, 0, 0);
    lv_obj_clear_flag(s_tools.bento_box, LV_OBJ_FLAG_SCROLLABLE);

#if ZVP_FEAT_FOCUS_BRACKET || ZVP_FEAT_FILM_BRACKET
    /* 三卡紧凑布局：对焦包围 / 胶片包围 / 自定义快门音，各 110 高、间距 12（总高 12+3*110+2*12=366） */
    const int32_t card_h    = 110;
    const int32_t card_gap  = 12;
    const int32_t title_y   = 8;
    const int32_t desc_y    = 40;
    const int32_t btn_y     = 66;
    const int32_t btn_h     = 36;
    const int32_t btn_w     = 180;
    int32_t card_y = 12;
    const int32_t snd_title_y  = 8;
    const int32_t snd_top_y    = 6;
    const int32_t snd_top_h    = 36;
    const int32_t snd_row_y    = 46;
    const int32_t snd_row_h    = 38;
    const int32_t snd_name_y   = 52;
    const int32_t snd_status_y = 86;
#else
    const int32_t card_h    = 170;
    const int32_t card_gap  = 12;
    const int32_t title_y   = 16;
    const int32_t desc_y    = 56;
    const int32_t btn_y     = 108;
    const int32_t btn_h     = 46;
    const int32_t btn_w     = 200;
    int32_t card_y = 12;
    const int32_t snd_title_y  = 16;
    const int32_t snd_top_y    = 12;
    const int32_t snd_top_h    = 40;
    const int32_t snd_row_y    = 70;
    const int32_t snd_row_h    = 46;
    const int32_t snd_name_y   = 80;
    const int32_t snd_status_y = card_h - 32;
#endif

#if ZVP_FEAT_FOCUS_BRACKET
    s_tools.card_fb = zvp_ui_make_panel(s_tools.bento_box, 16, card_y, 608, card_h, LV_OPA_COVER);
    lv_obj_set_style_bg_color(s_tools.card_fb, ZVP_COLOR_M1_CARD, 0);

    lv_obj_t *lt_fb = zvp_ui_make_label(s_tools.card_fb,
                                        ZVP_TR("对焦包围", "Focus Bracketing", "Focus Bracketing"),
                                        &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_set_pos(lt_fb, 16, title_y);
    s_tools.badge_fb = zvp_ui_make_m1_badge(s_tools.card_fb, &s_tools.lbl_fb_badge);
    lv_obj_align(s_tools.badge_fb, LV_ALIGN_TOP_RIGHT, -16, title_y + 2);

    s_tools.lbl_fb_desc = zvp_ui_make_label(s_tools.card_fb, "", &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_set_pos(s_tools.lbl_fb_desc, 16, desc_y);
    lv_obj_set_width(s_tools.lbl_fb_desc, 576);
    lv_label_set_long_mode(s_tools.lbl_fb_desc, LV_LABEL_LONG_CLIP);

    s_tools.btn_fb_start = lv_button_create(s_tools.card_fb);
    lv_obj_set_pos(s_tools.btn_fb_start, 16, btn_y);
    lv_obj_set_size(s_tools.btn_fb_start, btn_w, btn_h);
    zvp_ui_style_m1_mini_btn(s_tools.btn_fb_start, ZVP_UI_TONE_AMBER);
    lv_obj_add_event_cb(s_tools.btn_fb_start, on_fb_start_clicked, LV_EVENT_CLICKED, NULL);
    s_tools.lbl_fb_start = zvp_ui_make_label(s_tools.btn_fb_start,
                                             ZVP_TR("立即启动", "Start Now", "Bắt đầu"),
                                             &zvp_font_zh20, ZVP_COLOR_FOCUS_AMBER);
    lv_obj_center(s_tools.lbl_fb_start);

    s_tools.btn_fb_cfg = lv_button_create(s_tools.card_fb);
    lv_obj_set_pos(s_tools.btn_fb_cfg, 16 + btn_w + 12, btn_y);
    lv_obj_set_size(s_tools.btn_fb_cfg, btn_w, btn_h);
    zvp_ui_style_m1_mini_btn(s_tools.btn_fb_cfg, ZVP_UI_TONE_NEUTRAL);
    lv_obj_add_event_cb(s_tools.btn_fb_cfg, on_fb_cfg_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lbl_cfg = zvp_ui_make_label(s_tools.btn_fb_cfg,
                                          ZVP_TR("参数配置 >", "Config >", "Cài đặt >"),
                                          &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_center(lbl_cfg);
    card_y += card_h + card_gap;
#endif

#if ZVP_FEAT_FILM_BRACKET
    /* 胶片模拟包围磁贴：显示当前状态（未启用 / 已武装及槽位组合简称） */
    s_tools.card_fbrk = zvp_ui_make_panel(s_tools.bento_box, 16, card_y, 608, card_h, LV_OPA_COVER);
    lv_obj_set_style_bg_color(s_tools.card_fbrk, ZVP_COLOR_M1_CARD, 0);

    lv_obj_t *lt_fbrk = zvp_ui_make_label(s_tools.card_fbrk,
                                          ZVP_TR("胶片包围", "Film Simulation Bracketing", "Bao dải phim"),
                                          &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_set_pos(lt_fbrk, 16, title_y);
    s_tools.badge_fbrk = zvp_ui_make_m1_badge(s_tools.card_fbrk, &s_tools.lbl_fbrk_badge);
    lv_obj_align(s_tools.badge_fbrk, LV_ALIGN_TOP_RIGHT, -16, title_y + 2);

    s_tools.lbl_fbrk_desc = zvp_ui_make_label(s_tools.card_fbrk, "", &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_set_pos(s_tools.lbl_fbrk_desc, 16, desc_y);
    lv_obj_set_width(s_tools.lbl_fbrk_desc, 576);
    lv_label_set_long_mode(s_tools.lbl_fbrk_desc, LV_LABEL_LONG_CLIP);

    s_tools.btn_fbrk_arm = lv_button_create(s_tools.card_fbrk);
    lv_obj_set_pos(s_tools.btn_fbrk_arm, 16, btn_y);
    lv_obj_set_size(s_tools.btn_fbrk_arm, btn_w, btn_h);
    zvp_ui_style_m1_mini_btn(s_tools.btn_fbrk_arm, ZVP_UI_TONE_AMBER);
    lv_obj_add_event_cb(s_tools.btn_fbrk_arm, on_fbrk_arm_clicked, LV_EVENT_CLICKED, NULL);
    s_tools.lbl_fbrk_arm = zvp_ui_make_label(s_tools.btn_fbrk_arm,
                                             ZVP_TR("开启武装", "Arm", "Bật"),
                                             &zvp_font_zh20, ZVP_COLOR_FOCUS_AMBER);
    lv_obj_center(s_tools.lbl_fbrk_arm);

    s_tools.btn_fbrk_cfg = lv_button_create(s_tools.card_fbrk);
    lv_obj_set_pos(s_tools.btn_fbrk_cfg, 16 + btn_w + 12, btn_y);
    lv_obj_set_size(s_tools.btn_fbrk_cfg, btn_w, btn_h);
    zvp_ui_style_m1_mini_btn(s_tools.btn_fbrk_cfg, ZVP_UI_TONE_NEUTRAL);
    lv_obj_add_event_cb(s_tools.btn_fbrk_cfg, on_fbrk_cfg_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lbl_fbrk_cfg = zvp_ui_make_label(s_tools.btn_fbrk_cfg,
                                               ZVP_TR("参数配置 >", "Config >", "Cài đặt >"),
                                               &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_center(lbl_fbrk_cfg);
    card_y += card_h + card_gap;
#endif

    /* 快门音大卡 (16, card_y, 608, card_h) */
    s_tools.card_sound = zvp_ui_make_panel(s_tools.bento_box, 16, card_y, 608, card_h, LV_OPA_COVER);
    lv_obj_set_style_bg_color(s_tools.card_sound, ZVP_COLOR_M1_CARD, 0);

    lv_obj_t *lt_snd = zvp_ui_make_label(s_tools.card_sound,
                                         ZVP_TR("自定义快门音", "Custom Shutter Sound", "Âm thanh màn trập"),
                                         &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_set_pos(lt_snd, 16, snd_title_y);

    s_tools.btn_snd_enable = lv_button_create(s_tools.card_sound);
    lv_obj_set_pos(s_tools.btn_snd_enable, 338, snd_top_y);
    lv_obj_set_size(s_tools.btn_snd_enable, 122, snd_top_h);
    zvp_ui_style_m1_mini_btn(s_tools.btn_snd_enable, ZVP_UI_TONE_NEUTRAL);
    lv_obj_add_event_cb(s_tools.btn_snd_enable, on_snd_enable_clicked, LV_EVENT_CLICKED, NULL);
    s_tools.lbl_snd_enable = zvp_ui_make_label(s_tools.btn_snd_enable, ZVP_TR("已关闭", "OFF", "Tắt"),
                                               &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_center(s_tools.lbl_snd_enable);

    s_tools.btn_mini_enable = lv_button_create(s_tools.card_sound);
    lv_obj_set_pos(s_tools.btn_mini_enable, 470, snd_top_y);
    lv_obj_set_size(s_tools.btn_mini_enable, 122, snd_top_h);
    zvp_ui_style_m1_mini_btn(s_tools.btn_mini_enable, ZVP_UI_TONE_NEUTRAL);
    lv_obj_add_event_cb(s_tools.btn_mini_enable, on_mini_enable_clicked, LV_EVENT_CLICKED, NULL);
    s_tools.lbl_mini_enable = zvp_ui_make_label(s_tools.btn_mini_enable, ZVP_TR("浮窗: 关", "Mini: OFF", "Mini: Tắt"),
                                                &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_center(s_tools.lbl_mini_enable);

    s_tools.btn_snd_prev = lv_button_create(s_tools.card_sound);
    lv_obj_set_pos(s_tools.btn_snd_prev, 16, snd_row_y);
    lv_obj_set_size(s_tools.btn_snd_prev, 64, snd_row_h);
    zvp_ui_style_m1_mini_btn(s_tools.btn_snd_prev, ZVP_UI_TONE_NEUTRAL);
    lv_obj_add_event_cb(s_tools.btn_snd_prev, on_snd_prev_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lp = zvp_ui_make_label(s_tools.btn_snd_prev, "<", &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_center(lp);

    s_tools.lbl_snd_name = zvp_ui_make_label(s_tools.card_sound, "Suha", &zvp_font_zh20, ZVP_COLOR_FOCUS_AMBER);
    lv_obj_set_pos(s_tools.lbl_snd_name, 88, snd_name_y);
    lv_obj_set_width(s_tools.lbl_snd_name, 316);
    lv_obj_set_style_text_align(s_tools.lbl_snd_name, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(s_tools.lbl_snd_name, LV_LABEL_LONG_CLIP);

    s_tools.btn_snd_next = lv_button_create(s_tools.card_sound);
    lv_obj_set_pos(s_tools.btn_snd_next, 412, snd_row_y);
    lv_obj_set_size(s_tools.btn_snd_next, 64, snd_row_h);
    zvp_ui_style_m1_mini_btn(s_tools.btn_snd_next, ZVP_UI_TONE_NEUTRAL);
    lv_obj_add_event_cb(s_tools.btn_snd_next, on_snd_next_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *ln = zvp_ui_make_label(s_tools.btn_snd_next, ">", &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_center(ln);

    s_tools.btn_snd_test = lv_button_create(s_tools.card_sound);
    lv_obj_set_pos(s_tools.btn_snd_test, 486, snd_row_y);
    lv_obj_set_size(s_tools.btn_snd_test, 106, snd_row_h);
    zvp_ui_style_m1_mini_btn(s_tools.btn_snd_test, ZVP_UI_TONE_NEUTRAL);
    lv_obj_add_event_cb(s_tools.btn_snd_test, on_snd_test_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lt = zvp_ui_make_label(s_tools.btn_snd_test, ZVP_TR("试听", "Play", "Nghe"),
                                     &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_center(lt);

    s_tools.lbl_snd_status = zvp_ui_make_label(s_tools.card_sound, "", &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_set_pos(s_tools.lbl_snd_status, 16, snd_status_y);
    lv_obj_set_width(s_tools.lbl_snd_status, 576);
    lv_label_set_long_mode(s_tools.lbl_snd_status, LV_LABEL_LONG_CLIP);

#if ZVP_FEAT_FOCUS_BRACKET
    s_tools.sub_fb = lv_obj_create(page);
    lv_obj_set_pos(s_tools.sub_fb, 0, 0);
    lv_obj_set_size(s_tools.sub_fb, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(s_tools.sub_fb, 0, 0);
    lv_obj_set_style_border_width(s_tools.sub_fb, 0, 0);
    lv_obj_set_style_pad_all(s_tools.sub_fb, 0, 0);
    lv_obj_clear_flag(s_tools.sub_fb, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_tools.sub_fb, LV_OBJ_FLAG_HIDDEN);
    zvp_ui_fb_subpage_build(ui, s_tools.sub_fb, tools_exit_to_bento);
#endif

#if ZVP_FEAT_FILM_BRACKET
    s_tools.sub_fbrk = lv_obj_create(page);
    lv_obj_set_pos(s_tools.sub_fbrk, 0, 0);
    lv_obj_set_size(s_tools.sub_fbrk, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(s_tools.sub_fbrk, 0, 0);
    lv_obj_set_style_border_width(s_tools.sub_fbrk, 0, 0);
    lv_obj_set_style_pad_all(s_tools.sub_fbrk, 0, 0);
    lv_obj_clear_flag(s_tools.sub_fbrk, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_tools.sub_fbrk, LV_OBJ_FLAG_HIDDEN);
    zvp_ui_fbrk_subpage_build(ui, s_tools.sub_fbrk, tools_exit_to_bento);
#endif
}

static void tools_build_layers(zvp_ui_t *ui, lv_obj_t *scr)
{
#if ZVP_FEAT_FOCUS_BRACKET || ZVP_FEAT_FILM_BRACKET
#if ZVP_FEAT_FOCUS_BRACKET
    zvp_ui_fb_hud_build(ui, scr);
#endif
#if ZVP_FEAT_FILM_BRACKET
    zvp_ui_fbrk_hud_build(ui, scr);
#endif
#else
    (void)ui;
    (void)scr;
#endif
}

static void tools_refresh(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    if (!rt || !s_tools.card_sound) return;

#if ZVP_FEAT_FOCUS_BRACKET
    char fbs[96];
    bool fb_run = false;
    zvp_ui_fb_format_summary(rt, fbs, sizeof(fbs), &fb_run);
    zvp_ui_set_label_if_changed(s_tools.lbl_fb_desc, fbs);
    zvp_ui_set_m1_card_active(s_tools.card_fb, fb_run);
    zvp_ui_set_m1_badge(s_tools.badge_fb, s_tools.lbl_fb_badge,
                        fb_run ? ZVP_TR("拍摄中", "Running", "Đang chạy")
                               : zvp_fb_state_name(rt->fb.state),
                        fb_run ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL);
    zvp_ui_set_mini_btn_tone(s_tools.btn_fb_start, fb_run ? ZVP_UI_TONE_RED : ZVP_UI_TONE_AMBER);
    zvp_ui_set_label_if_changed(s_tools.lbl_fb_start,
                                fb_run ? ZVP_TR("停止拍摄", "Stop Now", "Dừng ngay")
                                       : ZVP_TR("立即启动", "Start Now", "Bắt đầu"));
    zvp_ui_fb_subpage_refresh(ui, rt);
#endif

#if ZVP_FEAT_FILM_BRACKET
    char fbrks[160];
    bool fbrk_act = false;
    zvp_ui_fbrk_format_summary(rt, fbrks, sizeof(fbrks), &fbrk_act);
    zvp_ui_set_label_if_changed(s_tools.lbl_fbrk_desc, fbrks);
    zvp_ui_set_m1_card_active(s_tools.card_fbrk, fbrk_act);
    {
        bool fb_running_now = false;
#if ZVP_FEAT_FOCUS_BRACKET
        fb_running_now = zvp_fb_is_running(&rt->fb);
#endif
        zvp_ui_set_m1_badge(s_tools.badge_fbrk, s_tools.lbl_fbrk_badge,
                            fbrk_act ? ZVP_TR("已武装", "Armed", "Đã bật")
                                     : ZVP_TR("未启用", "Idle", "Tắt"),
                            fbrk_act ? ZVP_UI_TONE_GREEN
                                     : (fb_running_now ? ZVP_UI_TONE_AMBER : ZVP_UI_TONE_NEUTRAL));
    }
    zvp_ui_set_mini_btn_tone(s_tools.btn_fbrk_arm, fbrk_act ? ZVP_UI_TONE_RED : ZVP_UI_TONE_AMBER);
    zvp_ui_set_label_if_changed(s_tools.lbl_fbrk_arm,
                                fbrk_act ? ZVP_TR("退出武装", "Disarm", "Tắt")
                                         : ZVP_TR("开启武装", "Arm", "Bật"));
    zvp_ui_fbrk_subpage_refresh(ui, rt);
#endif

    zvp_ui_set_mini_btn_tone(s_tools.btn_snd_enable,
                             rt->shutter_sound_enabled ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL);
    zvp_ui_set_label_if_changed(s_tools.lbl_snd_enable,
                                rt->shutter_sound_enabled ? ZVP_TR("已开启", "ON", "Bật")
                                                          : ZVP_TR("已关闭", "OFF", "Tắt"));

    zvp_ui_set_mini_btn_tone(s_tools.btn_mini_enable,
                             rt->mini_widget_enabled ? ZVP_UI_TONE_AMBER : ZVP_UI_TONE_NEUTRAL);
    zvp_ui_set_label_if_changed(s_tools.lbl_mini_enable,
                                rt->mini_widget_enabled ? ZVP_TR("浮窗: 开", "Mini: ON", "Mini: Bật")
                                                        : ZVP_TR("浮窗: 关", "Mini: OFF", "Mini: Tắt"));

    const char *cur_snd = rt->sound.selected_name[0]
                              ? rt->sound.selected_name
                              : ZVP_TR("内置: 苏哈", "Built-in: Suha", "Suha");
    zvp_ui_set_label_if_changed(s_tools.lbl_snd_name, cur_snd);

    char test_buf[128];
    if (rt->sound.last_error != 0) {
        snprintf(test_buf, sizeof(test_buf),
                 ZVP_TR("转换失败 err=%d (需 16bit PCM WAV)", "Convert err=%d (16b PCM WAV)", "Lỗi %d"),
                 (int)rt->sound.last_error);
    } else if (rt->sound.play_count > 0u) {
        snprintf(test_buf, sizeof(test_buf),
                 ZVP_TR("已播放 %u 次 (%uB F0) · %s", "Played %ux (%uB) · %s", "Phát %u (%uB) · %s"),
                 (unsigned)rt->sound.play_count, (unsigned)rt->sound.last_f0_bytes,
                 rt->sound.last_source_label);
    } else {
        snprintf(test_buf, sizeof(test_buf),
                 ZVP_TR("%s · WAV: PRIVATE/M4ROOT/GENERAL/SOUNDS",
                        "%s · WAV: PRIVATE/M4ROOT/GENERAL/SOUNDS",
                        "%s · WAV: PRIVATE/M4ROOT/GENERAL/SOUNDS"),
                 rt->sound.last_source_label[0] ? rt->sound.last_source_label : "SD");
    }
    zvp_ui_set_label_if_changed(s_tools.lbl_snd_status, test_buf);
}

static void tools_sync_overlay(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
#if ZVP_FEAT_FOCUS_BRACKET || ZVP_FEAT_FILM_BRACKET
    bool base_ok = rt && !rt->input.menu_visible && !rt->input.lut_drawer_open &&
                   !rt->input.playback_active;
#if ZVP_FEAT_FOCUS_BRACKET
    bool show_hud = base_ok && zvp_fb_is_running(&rt->fb);
    zvp_ui_fb_hud_sync(ui, show_hud);
#endif
#if ZVP_FEAT_FILM_BRACKET
    bool show_fbrk_hud = base_ok && zvp_fbrk_is_active(&rt->fbrk);
    zvp_ui_fbrk_hud_sync(ui, show_fbrk_hud);
#endif
#else
    (void)ui;
    (void)rt;
#endif
}

static lv_obj_t *tools_initial_focus(void)
{
#if ZVP_FEAT_FOCUS_BRACKET
    if (s_tools.submode == ZVP_TOOL_SUB_FB_CFG) {
        return zvp_ui_fb_subpage_initial_focus();
    }
#endif
#if ZVP_FEAT_FILM_BRACKET
    if (s_tools.submode == ZVP_TOOL_SUB_FBRK_CFG) {
        return zvp_ui_fbrk_subpage_initial_focus();
    }
#endif
#if ZVP_FEAT_FOCUS_BRACKET
    return s_tools.btn_fb_start;
#elif ZVP_FEAT_FILM_BRACKET
    return s_tools.btn_fbrk_arm;
#else
    return s_tools.btn_snd_enable;
#endif
}

static bool tools_handle_modal_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
#if ZVP_FEAT_FOCUS_BRACKET
    if (s_tools.submode == ZVP_TOOL_SUB_FB_CFG) {
        return zvp_ui_fb_subpage_on_key(ui, rt, act_mask);
    }
#endif
#if ZVP_FEAT_FILM_BRACKET
    if (s_tools.submode == ZVP_TOOL_SUB_FBRK_CFG) {
        return zvp_ui_fbrk_subpage_on_key(ui, rt, act_mask);
    }
#endif
#if !ZVP_FEAT_FOCUS_BRACKET && !ZVP_FEAT_FILM_BRACKET
    (void)ui;
    (void)rt;
    (void)act_mask;
#endif
    return false;
}

static bool tools_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    lv_obj_t *cur = ui->focused_obj;

#if ZVP_FEAT_FOCUS_BRACKET
    if (cur == s_tools.btn_fb_start) {
        if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) zvp_ui_shell_focus_active_tab(ui);
        else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT)) zvp_ui_set_focus_obj(ui, s_tools.btn_fb_cfg);
        else if (act_mask & ZVP_ACT_NAV_DOWN) {
#if ZVP_FEAT_FILM_BRACKET
            zvp_ui_set_focus_obj(ui, s_tools.btn_fbrk_arm);
#else
            zvp_ui_set_focus_obj(ui, s_tools.btn_snd_enable);
#endif
        } else if (act_mask & ZVP_ACT_NAV_ENTER) on_fb_start_clicked(NULL);
        return true;
    }
    if (cur == s_tools.btn_fb_cfg) {
        if (act_mask & ZVP_ACT_NAV_UP) zvp_ui_shell_focus_active_tab(ui);
        else if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV)) zvp_ui_set_focus_obj(ui, s_tools.btn_fb_start);
        else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
#if ZVP_FEAT_FILM_BRACKET
            zvp_ui_set_focus_obj(ui, s_tools.btn_fbrk_cfg);
#else
            zvp_ui_set_focus_obj(ui, s_tools.btn_snd_enable);
#endif
        } else if (act_mask & ZVP_ACT_NAV_ENTER) on_fb_cfg_clicked(NULL);
        return true;
    }
#endif

#if ZVP_FEAT_FILM_BRACKET
    if (cur == s_tools.btn_fbrk_arm) {
        if (act_mask & ZVP_ACT_NAV_UP) {
#if ZVP_FEAT_FOCUS_BRACKET
            zvp_ui_set_focus_obj(ui, s_tools.btn_fb_start);
#else
            zvp_ui_shell_focus_active_tab(ui);
#endif
        } else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_tools.btn_fbrk_cfg);
        } else if (act_mask & ZVP_ACT_NAV_DOWN) {
            zvp_ui_set_focus_obj(ui, s_tools.btn_snd_enable);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            on_fbrk_arm_clicked(NULL);
        }
        return true;
    }
    if (cur == s_tools.btn_fbrk_cfg) {
        if (act_mask & ZVP_ACT_NAV_UP) {
#if ZVP_FEAT_FOCUS_BRACKET
            zvp_ui_set_focus_obj(ui, s_tools.btn_fb_cfg);
#else
            zvp_ui_shell_focus_active_tab(ui);
#endif
        } else if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_tools.btn_fbrk_arm);
        } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_tools.btn_snd_enable);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            on_fbrk_cfg_clicked(NULL);
        }
        return true;
    }
#endif

    if (cur == s_tools.btn_snd_enable) {
        if (act_mask & ZVP_ACT_NAV_UP) {
#if ZVP_FEAT_FILM_BRACKET
            zvp_ui_set_focus_obj(ui, s_tools.btn_fbrk_arm);
#elif ZVP_FEAT_FOCUS_BRACKET
            zvp_ui_set_focus_obj(ui, s_tools.btn_fb_start);
#else
            zvp_ui_shell_focus_active_tab(ui);
#endif
        } else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_tools.btn_mini_enable);
        } else if (act_mask & ZVP_ACT_NAV_DOWN) {
            zvp_ui_set_focus_obj(ui, s_tools.btn_snd_prev);
        } else if (act_mask & ZVP_ACT_DIAL_PREV) {
#if ZVP_FEAT_FILM_BRACKET
            zvp_ui_set_focus_obj(ui, s_tools.btn_fbrk_cfg);
#elif ZVP_FEAT_FOCUS_BRACKET
            zvp_ui_set_focus_obj(ui, s_tools.btn_fb_cfg);
#else
            zvp_ui_shell_focus_active_tab(ui);
#endif
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_shutter_sound_toggle(rt, "key");
        }
        return true;
    }
    if (cur == s_tools.btn_mini_enable) {
        if (act_mask & ZVP_ACT_NAV_UP) {
#if ZVP_FEAT_FILM_BRACKET
            zvp_ui_set_focus_obj(ui, s_tools.btn_fbrk_cfg);
#elif ZVP_FEAT_FOCUS_BRACKET
            zvp_ui_set_focus_obj(ui, s_tools.btn_fb_cfg);
#else
            zvp_ui_shell_focus_active_tab(ui);
#endif
        } else if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_tools.btn_snd_enable);
        } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_tools.btn_snd_prev);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_mini_widget_toggle(rt, "key");
        }
        return true;
    }

    lv_obj_t *const snd_row[3] = { s_tools.btn_snd_prev, s_tools.btn_snd_next, s_tools.btn_snd_test };
    for (int i = 0; i < 3; ++i) {
        if (cur == snd_row[i]) {
            if (act_mask & ZVP_ACT_NAV_UP) {
                zvp_ui_set_focus_obj(ui, (i == 0) ? s_tools.btn_snd_enable : s_tools.btn_mini_enable);
            } else if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV)) {
                if (i > 0) zvp_ui_set_focus_obj(ui, snd_row[i - 1]);
                else zvp_ui_set_focus_obj(ui, s_tools.btn_mini_enable);
            } else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT)) {
                if (i < 2) zvp_ui_set_focus_obj(ui, snd_row[i + 1]);
            } else if (act_mask & ZVP_ACT_NAV_ENTER) {
                if (i == 0) zvp_ui_sound_trigger_step(-1, "key");
                else if (i == 1) zvp_ui_sound_trigger_step(1, "key");
                else zvp_ui_sound_trigger_play("key");
            }
            return true;
        }
    }
    return false;
}

static void tools_on_leave(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)rt;
#if ZVP_FEAT_FOCUS_BRACKET
    zvp_ui_fb_reset_state();
#endif
#if ZVP_FEAT_FILM_BRACKET
    zvp_ui_fbrk_reset_state();
#endif
    if (s_tools.submode != ZVP_TOOL_SUB_BENTO) {
        tools_enter_subpage(ui, ZVP_TOOL_SUB_BENTO);
    }
}

static void tools_reset_state(void)
{
    s_tools.submode = ZVP_TOOL_SUB_BENTO;
#if ZVP_FEAT_FOCUS_BRACKET
    zvp_ui_fb_reset_state();
#endif
#if ZVP_FEAT_FILM_BRACKET
    zvp_ui_fbrk_reset_state();
#endif
}

const zvp_ui_page_ops_t g_zvp_ui_page_tools = {
    .build             = tools_build,
    .build_layers      = tools_build_layers,
    .refresh           = tools_refresh,
    .sync_overlay      = tools_sync_overlay,
    .get_initial_focus = tools_initial_focus,
    .on_key            = tools_on_key,
    .handle_modal_key  = tools_handle_modal_key,
    .on_leave          = tools_on_leave,
    .reset_state       = tools_reset_state,
};
