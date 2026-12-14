#include "zvp_ui_internal.h"
#include <stdio.h>
#include <string.h>

typedef struct zvp_aspect_ui_ctx {
    lv_obj_t *btn_aspect_enable;
    lv_obj_t *badge_aspect_enable;
    lv_obj_t *lbl_aspect_badge;
    lv_obj_t *lbl_aspect_status;
    lv_obj_t *aspect_grid;
    lv_obj_t *aspect_btns[ZVP_ASPECT_PRESET_COUNT];
    lv_obj_t *btn_aspect_style;
    lv_obj_t *lbl_aspect_style;
    lv_obj_t *btn_aspect_guide;
    lv_obj_t *lbl_aspect_guide;
    lv_obj_t *btn_aspect_par;
    lv_obj_t *lbl_aspect_par;
} zvp_aspect_ui_ctx_t;

typedef struct zvp_aspect_ov_ctx {
    lv_obj_t *aspect_layer;
    lv_obj_t *aspect_bars[4];   /* top, bottom, left, right */
    lv_obj_t *aspect_frame_box; /* 中空构图外框线 */
    lv_obj_t *aspect_thirds[4]; /* 三分构图线（2 竖 2 横） */
} zvp_aspect_ov_ctx_t;

static zvp_aspect_ui_ctx_t s_asp;
static zvp_aspect_ov_ctx_t s_asp_ov;

static void trigger_aspect_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    zvp_aspect_set_enabled(&rt->aspect, !rt->aspect.enabled);
    zvp_aspect_recompute(&rt->aspect, zvp_input_is_ui_rotated_180(&rt->input));
    zvp_runtime_save_prefs();
    zvp_logf("ui aspect toggle -> en=%d preset=%s frame=(%d,%d,%d,%d) src=%s",
             rt->aspect.enabled ? 1 : 0,
             zvp_aspect_get_current_preset(&rt->aspect)->label,
             (int)rt->aspect.layout.frame_rect.x, (int)rt->aspect.layout.frame_rect.y,
             (int)rt->aspect.layout.frame_rect.w, (int)rt->aspect.layout.frame_rect.h,
             src ? src : "?");
    zvp_ui_refresh(&rt->ui);
    zvp_ui_sync_overlay(&rt->ui);
}

static void trigger_aspect_preset(zvp_runtime_t *rt, uint8_t idx, const char *src)
{
    if (!rt) return;
    if (!rt->aspect.enabled) {
        zvp_aspect_set_enabled(&rt->aspect, true);
    }
    zvp_aspect_select_preset(&rt->aspect, idx);
    zvp_aspect_recompute(&rt->aspect, zvp_input_is_ui_rotated_180(&rt->input));
    zvp_runtime_save_prefs();
    zvp_logf("ui aspect preset -> %s frame=(%d,%d,%d,%d) par=%u:%u src=%s",
             zvp_aspect_get_current_preset(&rt->aspect)->label,
             (int)rt->aspect.layout.frame_rect.x, (int)rt->aspect.layout.frame_rect.y,
             (int)rt->aspect.layout.frame_rect.w, (int)rt->aspect.layout.frame_rect.h,
             (unsigned)rt->aspect.layout.par_num, (unsigned)rt->aspect.layout.par_den,
             src ? src : "?");
    zvp_ui_refresh(&rt->ui);
    zvp_ui_sync_overlay(&rt->ui);
}

static void trigger_aspect_style_cycle(zvp_runtime_t *rt, int step, const char *src)
{
    if (!rt) return;
    zvp_aspect_cycle_style(&rt->aspect, step);
    zvp_runtime_save_prefs();
    zvp_logf("ui aspect style -> %s src=%s",
             zvp_aspect_style_name(rt->aspect.style), src ? src : "?");
    zvp_ui_refresh(&rt->ui);
    zvp_ui_sync_overlay(&rt->ui);
}

static void trigger_aspect_guide_cycle(zvp_runtime_t *rt, int step, const char *src)
{
    if (!rt) return;
    zvp_aspect_cycle_guide(&rt->aspect, step);
    zvp_runtime_save_prefs();
    zvp_logf("ui aspect guide -> %s src=%s",
             zvp_aspect_guide_name(rt->aspect.guide), src ? src : "?");
    zvp_ui_refresh(&rt->ui);
    zvp_ui_sync_overlay(&rt->ui);
}

static void trigger_aspect_par_cycle(zvp_runtime_t *rt, int step, const char *src)
{
    if (!rt) return;
    zvp_aspect_cycle_par_mode(&rt->aspect, step);
    zvp_aspect_recompute(&rt->aspect, zvp_input_is_ui_rotated_180(&rt->input));
    zvp_runtime_save_prefs();
    zvp_logf("ui aspect base -> %s view=(%d,%d,%d,%d) frame=(%d,%d,%d,%d) src=%s",
             zvp_aspect_par_mode_name(rt->aspect.par_mode),
             (int)rt->aspect.layout.view_rect.x, (int)rt->aspect.layout.view_rect.y,
             (int)rt->aspect.layout.view_rect.w, (int)rt->aspect.layout.view_rect.h,
             (int)rt->aspect.layout.frame_rect.x, (int)rt->aspect.layout.frame_rect.y,
             (int)rt->aspect.layout.frame_rect.w, (int)rt->aspect.layout.frame_rect.h,
             src ? src : "?");
    zvp_ui_refresh(&rt->ui);
    zvp_ui_sync_overlay(&rt->ui);
}

static void on_aspect_focus_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
}

static void on_aspect_badge_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_asp.btn_aspect_enable);
    trigger_aspect_toggle(rt, "touch_badge");
}

static void on_aspect_preset_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
    uintptr_t idx = (uintptr_t)lv_event_get_user_data(e);
    trigger_aspect_preset(rt, (uint8_t)idx, "touch");
}

static void on_aspect_style_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_asp.btn_aspect_style);
    trigger_aspect_style_cycle(rt, 1, "touch");
}

static void on_aspect_guide_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_asp.btn_aspect_guide);
    trigger_aspect_guide_cycle(rt, 1, "touch");
}

static void on_aspect_par_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_asp.btn_aspect_par);
    trigger_aspect_par_cycle(rt, 1, "touch");
}

static lv_obj_t *make_aspect_overlay_rect(lv_obj_t *parent, lv_color_t color, uint8_t bg_opa)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_style_bg_color(obj, color, 0);
    lv_obj_set_style_bg_opa(obj, bg_opa, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_radius(obj, 0, 0);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    return obj;
}

void zvp_ui_overlay_aspect_build(zvp_ui_t *ui, lv_obj_t *scr)
{
    (void)ui;
    memset(&s_asp_ov, 0, sizeof(s_asp_ov));

    s_asp_ov.aspect_layer = lv_obj_create(scr);
    lv_obj_remove_style_all(s_asp_ov.aspect_layer);
    lv_obj_set_pos(s_asp_ov.aspect_layer, 0, 0);
    lv_obj_set_size(s_asp_ov.aspect_layer, ZVP_SCREEN_WIDTH, ZVP_SCREEN_HEIGHT);
    lv_obj_set_style_bg_opa(s_asp_ov.aspect_layer, LV_OPA_TRANSP, 0);
    lv_obj_clear_flag(s_asp_ov.aspect_layer, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(s_asp_ov.aspect_layer, LV_OBJ_FLAG_SCROLLABLE);

    for (int i = 0; i < 4; ++i) {
        s_asp_ov.aspect_bars[i] = make_aspect_overlay_rect(s_asp_ov.aspect_layer, ZVP_COLOR_BG_BLACK, 115);
    }

    s_asp_ov.aspect_frame_box = lv_obj_create(s_asp_ov.aspect_layer);
    lv_obj_remove_style_all(s_asp_ov.aspect_frame_box);
    lv_obj_set_style_bg_opa(s_asp_ov.aspect_frame_box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(s_asp_ov.aspect_frame_box, ZVP_COLOR_WHITE, 0);
    lv_obj_set_style_border_width(s_asp_ov.aspect_frame_box, 1, 0);
    lv_obj_set_style_border_opa(s_asp_ov.aspect_frame_box, 180, 0);
    lv_obj_set_style_radius(s_asp_ov.aspect_frame_box, 0, 0);
    lv_obj_clear_flag(s_asp_ov.aspect_frame_box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(s_asp_ov.aspect_frame_box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_asp_ov.aspect_frame_box, LV_OBJ_FLAG_HIDDEN);

    for (int i = 0; i < 4; ++i) {
        s_asp_ov.aspect_thirds[i] = make_aspect_overlay_rect(s_asp_ov.aspect_layer, ZVP_COLOR_WHITE, 120);
    }

    lv_obj_add_flag(s_asp_ov.aspect_layer, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_background(s_asp_ov.aspect_layer);
}

static void apply_overlay_bar(lv_obj_t *bar, const zvp_aspect_rect_t *r, uint8_t opa)
{
    if (!bar) return;
    if (!r || r->w <= 0 || r->h <= 0 || opa == 0u) {
        lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_set_pos(bar, r->x, r->y);
    lv_obj_set_size(bar, r->w, r->h);
    lv_obj_set_style_bg_opa(bar, opa, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_HIDDEN);
}

static void apply_overlay_line(lv_obj_t *line, int16_t x, int16_t y, int16_t w, int16_t h, bool show)
{
    if (!line) return;
    if (!show || w <= 0 || h <= 0) {
        lv_obj_add_flag(line, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_set_pos(line, x, y);
    lv_obj_set_size(line, w, h);
    lv_obj_clear_flag(line, LV_OBJ_FLAG_HIDDEN);
}

void zvp_ui_overlay_aspect_sync(zvp_ui_t *ui, const zvp_runtime_t *rt, bool show_aspect)
{
    if (!ui || !ui->built || !s_asp_ov.aspect_layer || !rt) {
        return;
    }

    static bool s_prev_show = false;
    static zvp_aspect_layout_t s_prev_layout;
    static zvp_aspect_style_t s_prev_style = ZVP_ASPECT_STYLE_COUNT;
    static zvp_aspect_guide_t s_prev_guide = ZVP_ASPECT_GUIDE_COUNT;

    if (!show_aspect || !rt->aspect.layout.valid) {
        if (s_prev_show) {
            s_prev_show = false;
            lv_obj_add_flag(s_asp_ov.aspect_layer, LV_OBJ_FLAG_HIDDEN);
        }
        return;
    }

    const zvp_aspect_layout_t *ly = &rt->aspect.layout;
    bool unchanged = s_prev_show &&
                     s_prev_style == rt->aspect.style &&
                     s_prev_guide == rt->aspect.guide &&
                     memcmp(&s_prev_layout, ly, sizeof(*ly)) == 0;
    if (unchanged) {
        return;
    }

    s_prev_show = true;
    s_prev_style = rt->aspect.style;
    s_prev_guide = rt->aspect.guide;
    s_prev_layout = *ly;

    uint8_t mask_opa = zvp_aspect_style_opa(rt->aspect.style);
    apply_overlay_bar(s_asp_ov.aspect_bars[0], &ly->bar_top, mask_opa);
    apply_overlay_bar(s_asp_ov.aspect_bars[1], &ly->bar_bottom, mask_opa);
    apply_overlay_bar(s_asp_ov.aspect_bars[2], &ly->bar_left, mask_opa);
    apply_overlay_bar(s_asp_ov.aspect_bars[3], &ly->bar_right, mask_opa);

    if (rt->aspect.guide != ZVP_ASPECT_GUIDE_NONE &&
        ly->frame_rect.w > 2 && ly->frame_rect.h > 2) {
        int32_t bw = (rt->aspect.style == ZVP_ASPECT_STYLE_FRAME_ONLY) ? 2 : 1;
        uint8_t b_opa = (rt->aspect.style == ZVP_ASPECT_STYLE_FRAME_ONLY) ? 230u : 175u;
        lv_obj_set_pos(s_asp_ov.aspect_frame_box, ly->frame_rect.x, ly->frame_rect.y);
        lv_obj_set_size(s_asp_ov.aspect_frame_box, ly->frame_rect.w, ly->frame_rect.h);
        lv_obj_set_style_border_width(s_asp_ov.aspect_frame_box, bw, 0);
        lv_obj_set_style_border_opa(s_asp_ov.aspect_frame_box, b_opa, 0);
        lv_obj_clear_flag(s_asp_ov.aspect_frame_box, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_asp_ov.aspect_frame_box, LV_OBJ_FLAG_HIDDEN);
    }

    bool show_thirds = (rt->aspect.guide == ZVP_ASPECT_GUIDE_THIRDS) &&
                       (ly->frame_rect.w >= 30) && (ly->frame_rect.h >= 30);
    int16_t fx = ly->frame_rect.x;
    int16_t fy = ly->frame_rect.y;
    int16_t fw = ly->frame_rect.w;
    int16_t fh = ly->frame_rect.h;
    apply_overlay_line(s_asp_ov.aspect_thirds[0], (int16_t)(fx + fw / 3), fy, 1, fh, show_thirds);
    apply_overlay_line(s_asp_ov.aspect_thirds[1], (int16_t)(fx + (fw * 2) / 3), fy, 1, fh, show_thirds);
    apply_overlay_line(s_asp_ov.aspect_thirds[2], fx, (int16_t)(fy + fh / 3), fw, 1, show_thirds);
    apply_overlay_line(s_asp_ov.aspect_thirds[3], fx, (int16_t)(fy + (fh * 2) / 3), fw, 1, show_thirds);

    lv_obj_clear_flag(s_asp_ov.aspect_layer, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_background(s_asp_ov.aspect_layer);
}

static lv_obj_t *make_aspect_opt_btn(lv_obj_t *parent, const char *title, const char *init_val, lv_obj_t **out_lbl)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_size(btn, 128, 98);
    zvp_ui_style_mono_btn(btn);
    lv_obj_set_style_pad_hor(btn, 6, 0);
    lv_obj_set_style_pad_ver(btn, 10, 0);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(btn, 6, 0);

    zvp_ui_make_label(btn, title, &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_t *val = zvp_ui_make_label(btn, init_val, &zvp_font_zh24, ZVP_COLOR_WHITE);
    if (out_lbl) {
        *out_lbl = val;
    }
    return btn;
}

static void aspect_build(zvp_ui_t *ui, lv_obj_t *page)
{
    (void)ui;
    memset(&s_asp, 0, sizeof(s_asp));

    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(page, 10, 0);

    /* 1. 纵横比参考遮罩总开关 (430x84) */
    s_asp.btn_aspect_enable = zvp_ui_create_click_card(page, 430, 84);
    lv_obj_set_flex_flow(s_asp.btn_aspect_enable, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_asp.btn_aspect_enable, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(s_asp.btn_aspect_enable, on_aspect_focus_clicked, LV_EVENT_CLICKED, NULL);

    lv_obj_t *txt_box = lv_obj_create(s_asp.btn_aspect_enable);
    lv_obj_remove_style_all(txt_box);
    lv_obj_set_size(txt_box, 274, 62);
    lv_obj_set_flex_flow(txt_box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(txt_box, 3, 0);
    lv_obj_clear_flag(txt_box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(txt_box, LV_OBJ_FLAG_SCROLLABLE);
    zvp_ui_make_label(txt_box, ZVP_TR("纵横比取景遮罩", "Aspect Frame Mask", "Khung bố cục"), &zvp_font_zh24, ZVP_COLOR_WHITE);
    s_asp.lbl_aspect_status = zvp_ui_make_label(txt_box, ZVP_TR("已关闭 · 仅实时取景参考", "OFF · Live View guide only", "Tắt · Chỉ hiện khi ngắm"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);

    s_asp.badge_aspect_enable = zvp_ui_make_state_badge(s_asp.btn_aspect_enable, 114, 52, ZVP_TR("已关闭", "OFF", "Tắt"), &s_asp.lbl_aspect_badge);
    lv_obj_add_flag(s_asp.badge_aspect_enable, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_asp.badge_aspect_enable, on_aspect_badge_clicked, LV_EVENT_CLICKED, NULL);

    /* 2. 12 档构图纵横比 4x3 触控网格 (430x210) */
    lv_obj_t *grid_card = zvp_ui_create_card(page, 430, 210);
    lv_obj_set_style_pad_ver(grid_card, 11, 0);
    s_asp.aspect_grid = lv_obj_create(grid_card);
    lv_obj_remove_style_all(s_asp.aspect_grid);
    lv_obj_set_size(s_asp.aspect_grid, 402, 188);
    lv_obj_set_flex_flow(s_asp.aspect_grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(s_asp.aspect_grid, 8, 0);
    lv_obj_set_style_pad_column(s_asp.aspect_grid, 8, 0);
    lv_obj_clear_flag(s_asp.aspect_grid, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(s_asp.aspect_grid, LV_OBJ_FLAG_SCROLLABLE);

    size_t cnt = 0;
    const zvp_aspect_preset_t *presets = zvp_aspect_get_presets(&cnt);
    for (size_t i = 0; i < cnt && i < ZVP_ASPECT_PRESET_COUNT; ++i) {
        lv_obj_t *btn = lv_button_create(s_asp.aspect_grid);
        lv_obj_set_size(btn, 94, 56);
        zvp_ui_style_mono_btn(btn);
        lv_obj_add_event_cb(btn, on_aspect_preset_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        lv_obj_t *lbl = zvp_ui_make_label(btn, presets[i].label, &zvp_font_zh24, ZVP_COLOR_WHITE);
        lv_obj_center(lbl);
        s_asp.aspect_btns[i] = btn;
    }

    /* 3. 遮罩外观 / 辅助线 / 屏幕基准三项调节卡 (430x126) */
    lv_obj_t *opt_card = zvp_ui_create_card(page, 430, 126);
    lv_obj_set_style_pad_ver(opt_card, 13, 0);
    lv_obj_t *opt_row = lv_obj_create(opt_card);
    lv_obj_remove_style_all(opt_row);
    lv_obj_set_size(opt_row, 402, 100);
    lv_obj_set_flex_flow(opt_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(opt_row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(opt_row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(opt_row, LV_OBJ_FLAG_SCROLLABLE);

    s_asp.btn_aspect_style = make_aspect_opt_btn(opt_row, ZVP_TR("遮罩浓度", "Mask Dim", "Độ tối"), ZVP_TR("45%压暗", "45% Dim", "Tối 45%"), &s_asp.lbl_aspect_style);
    lv_obj_add_event_cb(s_asp.btn_aspect_style, on_aspect_style_clicked, LV_EVENT_CLICKED, NULL);

    s_asp.btn_aspect_guide = make_aspect_opt_btn(opt_row, ZVP_TR("参考辅助线", "Guides", "Đường kẻ"), ZVP_TR("构图框线", "Frame", "Viền"), &s_asp.lbl_aspect_guide);
    lv_obj_add_event_cb(s_asp.btn_aspect_guide, on_aspect_guide_clicked, LV_EVENT_CLICKED, NULL);

    s_asp.btn_aspect_par = make_aspect_opt_btn(opt_row, ZVP_TR("取景基准", "View Area", "Vùng ngắm"), ZVP_TR("自动跟画面", "Auto Frame", "Tự động"), &s_asp.lbl_aspect_par);
    lv_obj_add_event_cb(s_asp.btn_aspect_par, on_aspect_par_clicked, LV_EVENT_CLICKED, NULL);
}

static lv_obj_t *aspect_initial_focus(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)ui;
    (void)rt;
    return s_asp.btn_aspect_enable;
}

static bool aspect_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    lv_obj_t *cur = ui->focused_obj;
    if (cur == s_asp.btn_aspect_enable) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_ASPECT_RATIO]);
        } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_asp.aspect_btns[0]);
        } else if (act_mask & ZVP_ACT_DIAL_PREV) {
            zvp_ui_set_focus_obj(ui, s_asp.btn_aspect_par);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_aspect_toggle(rt, "key");
        }
        return true;
    }

    for (size_t i = 0; i < ZVP_ASPECT_PRESET_COUNT; ++i) {
        if (cur == s_asp.aspect_btns[i]) {
            if (act_mask & ZVP_ACT_NAV_ENTER) {
                trigger_aspect_preset(rt, (uint8_t)i, "key");
            } else if (act_mask & ZVP_ACT_DIAL_NEXT) {
                if (i + 1u < ZVP_ASPECT_PRESET_COUNT) {
                    zvp_ui_set_focus_obj(ui, s_asp.aspect_btns[i + 1u]);
                } else {
                    zvp_ui_set_focus_obj(ui, s_asp.btn_aspect_style);
                }
            } else if (act_mask & ZVP_ACT_DIAL_PREV) {
                if (i == 0u) {
                    zvp_ui_set_focus_obj(ui, s_asp.btn_aspect_enable);
                } else {
                    zvp_ui_set_focus_obj(ui, s_asp.aspect_btns[i - 1u]);
                }
            } else if (act_mask & ZVP_ACT_NAV_LEFT) {
                if ((i % 4u) == 0u) {
                    zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_ASPECT_RATIO]);
                } else {
                    zvp_ui_set_focus_obj(ui, s_asp.aspect_btns[i - 1u]);
                }
            } else if (act_mask & ZVP_ACT_NAV_RIGHT) {
                if ((i % 4u) < 3u && (i + 1u) < ZVP_ASPECT_PRESET_COUNT) {
                    zvp_ui_set_focus_obj(ui, s_asp.aspect_btns[i + 1u]);
                }
            } else if (act_mask & ZVP_ACT_NAV_UP) {
                if (i < 4u) {
                    zvp_ui_set_focus_obj(ui, s_asp.btn_aspect_enable);
                } else {
                    zvp_ui_set_focus_obj(ui, s_asp.aspect_btns[i - 4u]);
                }
            } else if (act_mask & ZVP_ACT_NAV_DOWN) {
                if (i + 4u < ZVP_ASPECT_PRESET_COUNT) {
                    zvp_ui_set_focus_obj(ui, s_asp.aspect_btns[i + 4u]);
                } else {
                    size_t col = i % 4u;
                    lv_obj_t *dst = (col == 0u) ? s_asp.btn_aspect_style
                                                : ((col <= 2u) ? s_asp.btn_aspect_guide : s_asp.btn_aspect_par);
                    zvp_ui_set_focus_obj(ui, dst);
                }
            }
            return true;
        }
    }

    if (cur == s_asp.btn_aspect_style) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_ASPECT_RATIO]);
        } else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_asp.btn_aspect_guide);
        } else if (act_mask & ZVP_ACT_DIAL_PREV) {
            zvp_ui_set_focus_obj(ui, s_asp.aspect_btns[ZVP_ASPECT_PRESET_COUNT - 1u]);
        } else if (act_mask & ZVP_ACT_NAV_UP) {
            zvp_ui_set_focus_obj(ui, s_asp.aspect_btns[8]);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_aspect_style_cycle(rt, 1, "key");
        }
        return true;
    }

    if (cur == s_asp.btn_aspect_guide) {
        if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_asp.btn_aspect_style);
        } else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_asp.btn_aspect_par);
        } else if (act_mask & ZVP_ACT_NAV_UP) {
            zvp_ui_set_focus_obj(ui, s_asp.aspect_btns[9]);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_aspect_guide_cycle(rt, 1, "key");
        }
        return true;
    }

    if (cur == s_asp.btn_aspect_par) {
        if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_asp.btn_aspect_guide);
        } else if (act_mask & ZVP_ACT_DIAL_NEXT) {
            zvp_ui_set_focus_obj(ui, s_asp.btn_aspect_enable);
        } else if (act_mask & ZVP_ACT_NAV_UP) {
            zvp_ui_set_focus_obj(ui, s_asp.aspect_btns[11]);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_aspect_par_cycle(rt, 1, "key");
        }
        return true;
    }

    zvp_ui_set_focus_obj(ui, s_asp.btn_aspect_enable);
    return true;
}

static void aspect_refresh(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)ui;
    if (!s_asp.btn_aspect_enable) return;

    const zvp_aspect_preset_t *cur_p = zvp_aspect_get_current_preset(&rt->aspect);
    zvp_ui_set_badge_checked(s_asp.badge_aspect_enable, s_asp.lbl_aspect_badge,
                             rt->aspect.enabled, rt->aspect.enabled ? ZVP_TR("已开启", "ON", "Bật") : ZVP_TR("已关闭", "OFF", "Tắt"));
    char asp_buf[96];
    if (rt->aspect.enabled && rt->aspect.layout.valid) {
        snprintf(asp_buf, sizeof(asp_buf), ZVP_TR("%s · %dx%d (画面 %dx%d)", "%s · %dx%d (View %dx%d)", "%s · %dx%d (ngắm %dx%d)"),
                 cur_p->label,
                 (int)rt->aspect.layout.frame_rect.w,
                 (int)rt->aspect.layout.frame_rect.h,
                 (int)rt->aspect.layout.view_rect.w,
                 (int)rt->aspect.layout.view_rect.h);
    } else {
        snprintf(asp_buf, sizeof(asp_buf), ZVP_TR("已选中 %s · 去底栏实拍基准 %dx%d", "Selected %s · View base %dx%d", "Đã chọn %s · Vùng ngắm %dx%d"),
                 cur_p->label,
                 (int)rt->aspect.layout.view_rect.w,
                 (int)rt->aspect.layout.view_rect.h);
    }
    lv_label_set_text(s_asp.lbl_aspect_status, asp_buf);
    lv_obj_set_style_opa(s_asp.aspect_grid, rt->aspect.enabled ? LV_OPA_COVER : 185, 0);

    for (size_t i = 0; i < ZVP_ASPECT_PRESET_COUNT; ++i) {
        lv_obj_t *btn = s_asp.aspect_btns[i];
        lv_obj_t *lbl = btn ? lv_obj_get_child(btn, 0) : NULL;
        if (!btn) continue;
        if (rt->aspect.preset_idx == (uint8_t)i) {
            lv_obj_add_state(btn, LV_STATE_CHECKED);
            if (lbl) lv_obj_set_style_text_color(lbl, ZVP_COLOR_BG_BLACK, 0);
        } else {
            lv_obj_clear_state(btn, LV_STATE_CHECKED);
            if (lbl) lv_obj_set_style_text_color(lbl, ZVP_COLOR_WHITE, 0);
        }
    }
    zvp_ui_set_label_if_changed(s_asp.lbl_aspect_style, zvp_aspect_style_name(rt->aspect.style));
    zvp_ui_set_label_if_changed(s_asp.lbl_aspect_guide, zvp_aspect_guide_name(rt->aspect.guide));
    zvp_ui_set_label_if_changed(s_asp.lbl_aspect_par, zvp_aspect_par_mode_name(rt->aspect.par_mode));
}

const zvp_ui_page_ops_t g_zvp_ui_page_aspect = {
    .build             = aspect_build,
    .build_layers      = NULL,
    .get_initial_focus = aspect_initial_focus,
    .on_enter          = NULL,
    .handle_modal_key  = NULL,
    .on_key            = aspect_on_key,
    .refresh           = aspect_refresh,
    .sync_overlay      = NULL
};
