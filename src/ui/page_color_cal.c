#include "zvp_ui_internal.h"
#include <stdio.h>
#include <string.h>

typedef struct zvp_cal_ui_ctx {
    zvp_cal_param_t sel_param;
    lv_obj_t       *btn_enable;
    lv_obj_t       *badge_enable;
    lv_obj_t       *lbl_badge;
    lv_obj_t       *btn_monitor;
    lv_obj_t       *lbl_monitor;
    lv_obj_t       *btn_bright;
    lv_obj_t       *lbl_bright;
    lv_obj_t       *btn_compare;
    lv_obj_t       *lbl_compare;
    lv_obj_t       *btn_preset;
    lv_obj_t       *lbl_preset;
    lv_obj_t       *btn_reset;
    lv_obj_t       *lbl_status;
} zvp_cal_ui_ctx_t;

typedef struct zvp_cal_layers_ctx {
    lv_obj_t *top_layer;
    lv_obj_t *lbl_top_param;
    lv_obj_t *btn_minus;
    lv_obj_t *btn_plus;

    lv_obj_t *fine_layer;
    lv_obj_t *param_btns[ZVP_CAL_PARAM_COUNT];
    lv_obj_t *param_vals[ZVP_CAL_PARAM_COUNT];
    lv_obj_t *btn_fine_reset;
} zvp_cal_layers_ctx_t;

static zvp_cal_ui_ctx_t     s_cal;
static zvp_cal_layers_ctx_t s_cal_ly;

static void trigger_cal_toggle_enable(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    bool next = !rt->color_cal.enabled;
    int rc = zvp_color_cal_set_enabled(&rt->color_cal, next, true, zvp_monotonic_ms());
    zvp_logf("[cal] toggle(%s) -> en=%d rc=%d msg=%s",
             src ? src : "?", next ? 1 : 0, rc, rt->color_cal.last_msg);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_cal_toggle_compare(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    int rc = zvp_color_cal_toggle_compare(&rt->color_cal, zvp_monotonic_ms());
    zvp_logf("[cal] compare(%s) -> en=%d cmp=%d rc=%d",
             src ? src : "?",
             rt->color_cal.enabled ? 1 : 0,
             rt->color_cal.compare_original ? 1 : 0,
             rc);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_cal_cycle_preset(zvp_runtime_t *rt, int step, const char *src)
{
    if (!rt) return;
    int cnt = (int)ZVP_CAL_PRESET_COUNT;
    int cur = (int)rt->color_cal.preset_idx;
    int next = ((cur + step) % cnt + cnt) % cnt;
    int rc = zvp_color_cal_select_preset(&rt->color_cal, (uint8_t)next, true, zvp_monotonic_ms());
    zvp_logf("[cal] preset(%s) -> idx=%d (%s) rc=%d",
             src ? src : "?", next, zvp_cal_get_preset((uint8_t)next)->name, rc);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_cal_step_param(zvp_runtime_t *rt, int delta, const char *src)
{
    if (!rt) return;
    if ((uint32_t)s_cal.sel_param >= ZVP_CAL_PARAM_COUNT) {
        s_cal.sel_param = ZVP_CAL_PARAM_TEMP;
    }
    int rc = zvp_color_cal_step_param(&rt->color_cal, s_cal.sel_param, delta, zvp_monotonic_ms());
    zvp_logf("[cal] step(%s) p=%u delta=%d val=%d rc=%d",
             src ? src : "?",
             (unsigned)s_cal.sel_param, delta,
             (int)rt->color_cal.params.vals[s_cal.sel_param], rc);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_cal_cycle_bright(zvp_runtime_t *rt, int step, const char *src)
{
    if (!rt) return;
    int rc = zvp_color_cal_step_bright(&rt->color_cal, step, true, zvp_monotonic_ms());
    zvp_logf("[cal] bright(%s) step=%d -> lvl=%u (%s) rc=%d",
             src ? src : "?", step,
             (unsigned)rt->color_cal.active_bright,
             zvp_cal_bright_label(rt->color_cal.active_bright, true),
             rc);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_cal_reset(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    int rc = zvp_color_cal_reset_params(&rt->color_cal, true, zvp_monotonic_ms());
    zvp_logf("[cal] reset(%s) rc=%d", src ? src : "?", rc);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_cal_cycle_monitor(zvp_runtime_t *rt, int step, const char *src)
{
    if (!rt) return;
    int rc = zvp_color_cal_cycle_monitor_lut(&rt->color_cal, step, true, zvp_monotonic_ms());
    zvp_logf("[cal] monitor(%s) step=%d -> mode=%u (%s) rc=%d",
             src ? src : "?", step,
             (unsigned)rt->color_cal.monitor_lut,
             zvp_cal_monitor_label(rt->color_cal.monitor_lut, true),
             rc);
    zvp_ui_refresh(&rt->ui);
}

static void on_cal_enable_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_cal.btn_enable);
    trigger_cal_toggle_enable(rt, "touch");
}

static void on_cal_monitor_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_cal.btn_monitor);
    trigger_cal_cycle_monitor(rt, 1, "touch");
}

static void on_cal_bright_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_cal.btn_bright);
    trigger_cal_cycle_bright(rt, 1, "touch");
}

static void on_cal_compare_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_cal.btn_compare);
    trigger_cal_toggle_compare(rt, "touch");
}

static void on_cal_preset_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_cal.btn_preset);
    trigger_cal_cycle_preset(rt, 1, "touch");
}

static void on_cal_reset_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_cal.btn_reset);
    trigger_cal_reset(rt, "touch");
}

static void on_cal_minus_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    trigger_cal_step_param(rt, -1, "touch_minus");
}

static void on_cal_plus_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    trigger_cal_step_param(rt, 1, "touch_plus");
}

static void on_cal_param_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    uint32_t idx = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    if (idx >= ZVP_CAL_PARAM_COUNT) return;
    s_cal.sel_param = (zvp_cal_param_t)idx;
    if (s_cal_ly.param_btns[idx]) {
        zvp_ui_set_focus_obj(&rt->ui, s_cal_ly.param_btns[idx]);
    }
    zvp_ui_refresh(&rt->ui);
}

static void on_cal_fine_reset_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    if (s_cal_ly.btn_fine_reset) {
        zvp_ui_set_focus_obj(&rt->ui, s_cal_ly.btn_fine_reset);
    }
    trigger_cal_reset(rt, "touch_fine_reset");
}

static lv_obj_t *make_cal_side_btn(lv_obj_t *parent, int32_t h, const char *title,
                                   const char *init_sub, lv_obj_t **out_sub)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_size(btn, 122, h);
    zvp_ui_style_mono_btn(btn);
    lv_obj_set_style_pad_hor(btn, 4, 0);
    lv_obj_set_style_pad_ver(btn, 4, 0);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(btn, 2, 0);

    zvp_ui_make_label(btn, title, &zvp_font_zh20, ZVP_COLOR_WHITE);
    if (out_sub) {
        *out_sub = zvp_ui_make_label(btn, init_sub, &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
        lv_label_set_long_mode(*out_sub, LV_LABEL_LONG_CLIP);
    }
    return btn;
}

static void cal_build(zvp_ui_t *ui, lv_obj_t *page)
{
    (void)ui;
    memset(&s_cal, 0, sizeof(s_cal));

    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(page, 4, 0);

    /* 1. 总开关按钮卡 (122x58) */
    s_cal.btn_enable = zvp_ui_create_click_card(page, 122, 58);
    lv_obj_set_style_pad_hor(s_cal.btn_enable, 6, 0);
    lv_obj_set_style_pad_ver(s_cal.btn_enable, 2, 0);
    lv_obj_set_flex_flow(s_cal.btn_enable, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(s_cal.btn_enable, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(s_cal.btn_enable, 2, 0);
    lv_obj_add_event_cb(s_cal.btn_enable, on_cal_enable_clicked, LV_EVENT_CLICKED, NULL);
    zvp_ui_make_label(s_cal.btn_enable, ZVP_TR("屏幕校色", "Display Cal", "Cân màu LCD"), &zvp_font_zh20, ZVP_COLOR_WHITE);
    s_cal.badge_enable = zvp_ui_make_state_badge(s_cal.btn_enable, 104, 24, ZVP_TR("已关闭", "OFF", "Tắt"), &s_cal.lbl_badge);
    lv_obj_set_style_text_font(s_cal.lbl_badge, &zvp_font_zh18, 0);

    /* 2. 仅监看 S-Log/HLG 还原 LUT */
    s_cal.btn_monitor = make_cal_side_btn(page, 54, ZVP_TR("监看还原", "Mon LUT", "LUT Xem"), ZVP_TR("关闭", "OFF", "Tắt"), &s_cal.lbl_monitor);
    lv_obj_add_event_cb(s_cal.btn_monitor, on_cal_monitor_clicked, LV_EVENT_CLICKED, NULL);

    /* 3. 原生亮度档位切换按钮 */
    s_cal.btn_bright = make_cal_side_btn(page, 49, ZVP_TR("亮度档位", "Bright", "Độ sáng"), ZVP_TR("标准  0", "Std   0", "Chuẩn 0"), &s_cal.lbl_bright);
    lv_obj_add_event_cb(s_cal.btn_bright, on_cal_bright_clicked, LV_EVENT_CLICKED, NULL);

    /* 4. 一键对比原色按钮 */
    s_cal.btn_compare = make_cal_side_btn(page, 49, ZVP_TR("对比原色", "Compare", "So sánh"), ZVP_TR("切换基准", "Toggle Orig", "Xem màu gốc"), &s_cal.lbl_compare);
    lv_obj_add_event_cb(s_cal.btn_compare, on_cal_compare_clicked, LV_EVENT_CLICKED, NULL);

    /* 5. 校色预设循环按钮 */
    s_cal.btn_preset = make_cal_side_btn(page, 49, ZVP_TR("校色预设", "Preset", "Mẫu màu"), ZVP_TR("自定义", "Custom", "Tùy chỉnh"), &s_cal.lbl_preset);
    lv_obj_add_event_cb(s_cal.btn_preset, on_cal_preset_clicked, LV_EVENT_CLICKED, NULL);

    /* 6. 当前亮度参数归零 */
    s_cal.btn_reset = lv_button_create(page);
    lv_obj_set_size(s_cal.btn_reset, 122, 38);
    zvp_ui_style_mono_btn(s_cal.btn_reset);
    lv_obj_add_event_cb(s_cal.btn_reset, on_cal_reset_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lbl_z = zvp_ui_make_label(s_cal.btn_reset, ZVP_TR("全部归零", "Reset All", "Đặt lại hết"), &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_center(lbl_z);

    /* 7. 状态摘要卡 */
    lv_obj_t *st_card = zvp_ui_create_card(page, 122, 116);
    lv_obj_set_style_pad_hor(st_card, 6, 0);
    lv_obj_set_style_pad_ver(st_card, 4, 0);
    lv_obj_set_flex_flow(st_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(st_card, 2, 0);
    zvp_ui_make_label(st_card, ZVP_TR("11bit 仅屏显", "11bit LCD", "LCD 11-bit"), &zvp_font_zh18, ZVP_COLOR_WHITE);
    s_cal.lbl_status = zvp_ui_make_label(st_card, ZVP_TR("纯RAM无损", "RAM Only", "Chỉ RAM"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_set_width(s_cal.lbl_status, 108);
    lv_label_set_long_mode(s_cal.lbl_status, LV_LABEL_LONG_WRAP);
}

static void cal_build_layers(zvp_ui_t *ui, lv_obj_t *scr)
{
    (void)ui;
    memset(&s_cal_ly, 0, sizeof(s_cal_ly));

    /* 右上角极窄步进胶囊 (252, 8, 380x40) */
    s_cal_ly.top_layer = lv_obj_create(scr);
    lv_obj_set_pos(s_cal_ly.top_layer, 252, 8);
    lv_obj_set_size(s_cal_ly.top_layer, 380, 40);
    zvp_ui_style_glass_panel(s_cal_ly.top_layer, 8);
    lv_obj_set_style_pad_hor(s_cal_ly.top_layer, 8, 0);
    lv_obj_set_style_pad_ver(s_cal_ly.top_layer, 4, 0);
    lv_obj_set_flex_flow(s_cal_ly.top_layer, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_cal_ly.top_layer, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(s_cal_ly.top_layer, 6, 0);
    lv_obj_clear_flag(s_cal_ly.top_layer, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(s_cal_ly.top_layer, LV_OBJ_FLAG_SCROLLABLE);

    s_cal_ly.lbl_top_param = zvp_ui_make_label(s_cal_ly.top_layer, ZVP_TR("色温: 0", "Temp: 0", "Nhiệt độ: 0"), &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_set_width(s_cal_ly.lbl_top_param, 254);
    lv_label_set_long_mode(s_cal_ly.lbl_top_param, LV_LABEL_LONG_CLIP);

    s_cal_ly.btn_minus = lv_button_create(s_cal_ly.top_layer);
    lv_obj_set_size(s_cal_ly.btn_minus, 46, 30);
    zvp_ui_style_mono_btn(s_cal_ly.btn_minus);
    lv_obj_set_style_radius(s_cal_ly.btn_minus, 6, 0);
    lv_obj_add_event_cb(s_cal_ly.btn_minus, on_cal_minus_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lm = zvp_ui_make_label(s_cal_ly.btn_minus, "-", &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_center(lm);

    s_cal_ly.btn_plus = lv_button_create(s_cal_ly.top_layer);
    lv_obj_set_size(s_cal_ly.btn_plus, 46, 30);
    zvp_ui_style_mono_btn(s_cal_ly.btn_plus);
    lv_obj_set_style_radius(s_cal_ly.btn_plus, 6, 0);
    lv_obj_add_event_cb(s_cal_ly.btn_plus, on_cal_plus_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lp = zvp_ui_make_label(s_cal_ly.btn_plus, "+", &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_center(lp);

    lv_obj_add_flag(s_cal_ly.top_layer, LV_OBJ_FLAG_HIDDEN);

    /* 右下 1x9 独立全透明参数磁贴条，贴于原厂 52px 黑条上方 (252, 378, 380x44) */
    s_cal_ly.fine_layer = lv_obj_create(scr);
    lv_obj_remove_style_all(s_cal_ly.fine_layer);
    lv_obj_set_pos(s_cal_ly.fine_layer, 252, 378);
    lv_obj_set_size(s_cal_ly.fine_layer, 380, 44);
    lv_obj_set_style_bg_opa(s_cal_ly.fine_layer, LV_OPA_TRANSP, 0);
    lv_obj_set_flex_flow(s_cal_ly.fine_layer, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_cal_ly.fine_layer, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(s_cal_ly.fine_layer, 2, 0);
    lv_obj_clear_flag(s_cal_ly.fine_layer, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(s_cal_ly.fine_layer, LV_OBJ_FLAG_SCROLLABLE);

    static const char *const k_cal_short[ZVP_CAL_PARAM_COUNT] = {
        ZVP_TR("色温", "Temp", "Nhiệt"),
        ZVP_TR("色调", "Tint", "Sắc"),
        ZVP_TR("饱和", "Sat", "BH"),
        ZVP_TR("对比", "Con", "TP"),
        ZVP_TR("伽马", "Gam", "Gam"),
        ZVP_TR("红", "R", "R"),
        ZVP_TR("绿", "G", "G"),
        ZVP_TR("蓝", "B", "B")
    };
    for (uint32_t i = 0u; i < ZVP_CAL_PARAM_COUNT; i++) {
        lv_obj_t *tile = lv_button_create(s_cal_ly.fine_layer);
        lv_obj_set_size(tile, 40, 44);
        zvp_ui_style_fine_tile(tile);
        lv_obj_set_style_pad_hor(tile, 0, 0);
        lv_obj_set_style_pad_ver(tile, 2, 0);
        lv_obj_set_flex_flow(tile, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(tile, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(tile, -2, 0);
        lv_obj_add_event_cb(tile, on_cal_param_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);

        lv_obj_t *lbl_t = zvp_ui_make_label(tile, k_cal_short[i], &zvp_font_zh18, ZVP_COLOR_WHITE);
        lv_label_set_long_mode(lbl_t, LV_LABEL_LONG_CLIP);
        s_cal_ly.param_vals[i] = zvp_ui_make_label(tile, "0", &zvp_font_zh18, ZVP_COLOR_WHITE);
        lv_label_set_long_mode(s_cal_ly.param_vals[i], LV_LABEL_LONG_CLIP);
        s_cal_ly.param_btns[i] = tile;
    }

    s_cal_ly.btn_fine_reset = lv_button_create(s_cal_ly.fine_layer);
    lv_obj_set_size(s_cal_ly.btn_fine_reset, 42, 44);
    zvp_ui_style_fine_tile(s_cal_ly.btn_fine_reset);
    lv_obj_set_style_pad_hor(s_cal_ly.btn_fine_reset, 0, 0);
    lv_obj_set_style_pad_ver(s_cal_ly.btn_fine_reset, 2, 0);
    lv_obj_set_flex_flow(s_cal_ly.btn_fine_reset, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(s_cal_ly.btn_fine_reset, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(s_cal_ly.btn_fine_reset, -2, 0);
    lv_obj_add_event_cb(s_cal_ly.btn_fine_reset, on_cal_fine_reset_clicked, LV_EVENT_CLICKED, NULL);
    zvp_ui_make_label(s_cal_ly.btn_fine_reset, "\xee\x80\x87", &zvp_font_lut_icons, ZVP_COLOR_WHITE);
    lv_obj_t *lbl_cr = zvp_ui_make_label(s_cal_ly.btn_fine_reset, ZVP_TR("重置", "Rst", "Gốc"), &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_label_set_long_mode(lbl_cr, LV_LABEL_LONG_CLIP);

    lv_obj_add_flag(s_cal_ly.fine_layer, LV_OBJ_FLAG_HIDDEN);
}

static lv_obj_t *cal_initial_focus(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)ui;
    (void)rt;
    return s_cal.btn_enable;
}

static void cal_on_enter(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    if (rt && zvp_color_cal_sync_external_bright(&rt->color_cal, zvp_monotonic_ms())) {
        zvp_ui_refresh(ui);
    }
}

static bool cal_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    lv_obj_t *cur = ui->focused_obj;
    lv_obj_t *side_btns[6] = {
        s_cal.btn_enable, s_cal.btn_monitor, s_cal.btn_bright,
        s_cal.btn_compare, s_cal.btn_preset, s_cal.btn_reset
    };
    for (int s = 0; s < 6; s++) {
        if (cur == side_btns[s]) {
            if (act_mask & ZVP_ACT_NAV_LEFT) {
                zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_COLOR_CAL]);
            } else if (act_mask & ZVP_ACT_NAV_RIGHT) {
                uint32_t p = ((uint32_t)s_cal.sel_param < ZVP_CAL_PARAM_COUNT)
                                 ? (uint32_t)s_cal.sel_param
                                 : 0u;
                s_cal.sel_param = (zvp_cal_param_t)p;
                if (s_cal_ly.param_btns[p]) {
                    zvp_ui_set_focus_obj(ui, s_cal_ly.param_btns[p]);
                }
                zvp_ui_refresh(ui);
            } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
                zvp_ui_set_focus_obj(ui, side_btns[(s + 5) % 6]);
            } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
                zvp_ui_set_focus_obj(ui, side_btns[(s + 1) % 6]);
            } else if (act_mask & ZVP_ACT_NAV_ENTER) {
                if (s == 0) trigger_cal_toggle_enable(rt, "key");
                else if (s == 1) trigger_cal_cycle_monitor(rt, 1, "key");
                else if (s == 2) trigger_cal_cycle_bright(rt, 1, "key");
                else if (s == 3) trigger_cal_toggle_compare(rt, "key");
                else if (s == 4) trigger_cal_cycle_preset(rt, 1, "key");
                else trigger_cal_reset(rt, "key");
            }
            return true;
        }
    }

    lv_obj_t *fine_row[9] = {
        s_cal_ly.param_btns[0], s_cal_ly.param_btns[1], s_cal_ly.param_btns[2],
        s_cal_ly.param_btns[3], s_cal_ly.param_btns[4], s_cal_ly.param_btns[5],
        s_cal_ly.param_btns[6], s_cal_ly.param_btns[7], s_cal_ly.btn_fine_reset
    };
    for (int f = 0; f < 9; f++) {
        if (cur == fine_row[f]) {
            if (act_mask & ZVP_ACT_NAV_LEFT) {
                if (f == 0) {
                    zvp_ui_set_focus_obj(ui, s_cal.btn_enable);
                } else {
                    int prev = f - 1;
                    if (prev < (int)ZVP_CAL_PARAM_COUNT) {
                        s_cal.sel_param = (zvp_cal_param_t)prev;
                    }
                    zvp_ui_set_focus_obj(ui, fine_row[prev]);
                    zvp_ui_refresh(ui);
                }
            } else if (act_mask & ZVP_ACT_NAV_RIGHT) {
                if (f < 8) {
                    int next = f + 1;
                    if (next < (int)ZVP_CAL_PARAM_COUNT) {
                        s_cal.sel_param = (zvp_cal_param_t)next;
                    }
                    zvp_ui_set_focus_obj(ui, fine_row[next]);
                    zvp_ui_refresh(ui);
                }
            } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_NEXT)) {
                if (f < (int)ZVP_CAL_PARAM_COUNT) {
                    s_cal.sel_param = (zvp_cal_param_t)f;
                    trigger_cal_step_param(rt, 1, "key_inc");
                }
            } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_PREV)) {
                if (f < (int)ZVP_CAL_PARAM_COUNT) {
                    s_cal.sel_param = (zvp_cal_param_t)f;
                    trigger_cal_step_param(rt, -1, "key_dec");
                }
            } else if (act_mask & ZVP_ACT_NAV_ENTER) {
                if (f == 8) {
                    trigger_cal_reset(rt, "key_fine_reset");
                } else {
                    /* 调参过程中按 OK 键即刻一键对比原色，再按恢复，提升盲操校色效率 */
                    trigger_cal_toggle_compare(rt, "key_fine_cmp");
                }
            }
            return true;
        }
    }

    zvp_ui_set_focus_obj(ui, s_cal.btn_enable);
    return true;
}

static void cal_refresh(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)ui;
    if (!s_cal.btn_enable) return;

    bool cal_on = rt->color_cal.enabled;
    bool mon_on = (rt->color_cal.monitor_lut > ZVP_CAL_MON_OFF &&
                   rt->color_cal.monitor_lut < ZVP_CAL_MON_COUNT);
    bool cal_cmp = (cal_on || mon_on) && rt->color_cal.compare_original;
    zvp_ui_set_badge_checked(s_cal.badge_enable, s_cal.lbl_badge,
                             cal_on, cal_on ? ZVP_TR("已开启", "ON", "Bật") : ZVP_TR("已关闭", "OFF", "Tắt"));
    if (s_cal.btn_monitor && s_cal.lbl_monitor) {
        if (mon_on) {
            lv_obj_add_state(s_cal.btn_monitor, LV_STATE_CHECKED);
            lv_obj_t *t = lv_obj_get_child(s_cal.btn_monitor, 0);
            if (t) lv_obj_set_style_text_color(t, ZVP_COLOR_BG_BLACK, 0);
            lv_obj_set_style_text_color(s_cal.lbl_monitor, ZVP_COLOR_BG_BLACK, 0);
        } else {
            lv_obj_clear_state(s_cal.btn_monitor, LV_STATE_CHECKED);
            lv_obj_t *t = lv_obj_get_child(s_cal.btn_monitor, 0);
            if (t) lv_obj_set_style_text_color(t, ZVP_COLOR_WHITE, 0);
            lv_obj_set_style_text_color(s_cal.lbl_monitor, ZVP_COLOR_TEXT_SUB, 0);
        }
        zvp_ui_set_label_if_changed(s_cal.lbl_monitor,
                                    zvp_cal_monitor_label(rt->color_cal.monitor_lut, true));
    }
    if (s_cal.btn_compare && s_cal.lbl_compare) {
        if (cal_cmp) {
            lv_obj_add_state(s_cal.btn_compare, LV_STATE_CHECKED);
            lv_obj_t *t = lv_obj_get_child(s_cal.btn_compare, 0);
            if (t) lv_obj_set_style_text_color(t, ZVP_COLOR_BG_BLACK, 0);
            lv_obj_set_style_text_color(s_cal.lbl_compare, ZVP_COLOR_BG_BLACK, 0);
            zvp_ui_set_label_if_changed(s_cal.lbl_compare, ZVP_TR("原色预览中", "Orig Preview", "Xem màu gốc"));
        } else {
            lv_obj_clear_state(s_cal.btn_compare, LV_STATE_CHECKED);
            lv_obj_t *t = lv_obj_get_child(s_cal.btn_compare, 0);
            if (t) lv_obj_set_style_text_color(t, ZVP_COLOR_WHITE, 0);
            lv_obj_set_style_text_color(s_cal.lbl_compare, ZVP_COLOR_TEXT_SUB, 0);
            zvp_ui_set_label_if_changed(s_cal.lbl_compare,
                                        (cal_on || mon_on) ? ZVP_TR("生效中", "Active", "Đang bật")
                                                           : ZVP_TR("点击对比", "Tap Compare", "Chạm so sánh"));
        }
    }
    if (s_cal.lbl_bright) {
        zvp_ui_set_label_if_changed(s_cal.lbl_bright,
                                    zvp_cal_bright_label(rt->color_cal.active_bright, false));
    }
    if (s_cal.lbl_preset) {
        const zvp_cal_preset_info_t *pi = zvp_cal_get_preset(rt->color_cal.preset_idx);
        zvp_ui_set_label_if_changed(s_cal.lbl_preset, pi ? pi->short_name : ZVP_TR("自定义", "Custom", "Tùy chỉnh"));
    }
    if (s_cal.lbl_status) {
        char stbuf[96];
        if (mon_on && !cal_cmp) {
            snprintf(stbuf, sizeof(stbuf), ZVP_TR("仅屏显·零污染\n%s 重刷:%u", "Clean LCD Only\n%s Sync:%u", "Chỉ LCD·Sạch\n%s Đồng bộ:%u"),
                     zvp_cal_monitor_label(rt->color_cal.monitor_lut, true),
                     (unsigned)rt->color_cal.reapply_count);
        } else {
            snprintf(stbuf, sizeof(stbuf), ZVP_TR("档位:%s\n%s 重刷:%u", "Br:%s\n%s Sync:%u", "Sáng:%s\n%s Đồng bộ:%u"),
                     zvp_cal_bright_label(rt->color_cal.active_bright, true),
                     rt->color_cal.factory_captured ? ZVP_TR("基准OK", "BaseOK", "Có gốc") : ZVP_TR("待采集", "NoBase", "Thiếu gốc"),
                     (unsigned)rt->color_cal.reapply_count);
        }
        zvp_ui_set_label_if_changed(s_cal.lbl_status, stbuf);
    }

    static const char *const k_cal_top_names[ZVP_CAL_PARAM_COUNT] = {
        ZVP_TR("色温(暖/冷)", "Temp (W/C)", "Nhiệt độ (ấm/lạnh)"),
        ZVP_TR("色调(红/绿)", "Tint (R/G)", "Sắc (đỏ/lục)"),
        ZVP_TR("饱和度", "Saturation", "Độ bão hòa"),
        ZVP_TR("对比度", "Contrast", "Tương phản"),
        ZVP_TR("伽马(明暗)", "Gamma", "Gamma"),
        ZVP_TR("红增益(R)", "Red Gain (R)", "Kênh đỏ (R)"),
        ZVP_TR("绿增益(G)", "Green Gain (G)", "Kênh lục (G)"),
        ZVP_TR("蓝增益(B)", "Blue Gain (B)", "Kênh lam (B)")
    };
    uint32_t sel_p = ((uint32_t)s_cal.sel_param < ZVP_CAL_PARAM_COUNT)
                         ? (uint32_t)s_cal.sel_param
                         : 0u;
    if (s_cal_ly.lbl_top_param) {
        const char *br_s = zvp_cal_bright_label(rt->color_cal.active_bright, true);
        if (cal_cmp) {
            char cbuf[64];
            snprintf(cbuf, sizeof(cbuf),
                     ZVP_TR("[%s] 原色对比中 · OK恢复", "[%s] Compare · OK restore", "[%s] So màu · OK để về"), br_s);
            zvp_ui_set_label_if_changed(s_cal_ly.lbl_top_param, cbuf);
        } else {
            int v = (int)rt->color_cal.params.vals[sel_p];
            char tbuf[64];
            snprintf(tbuf, sizeof(tbuf), "[%s] %s: %s%d",
                     br_s, k_cal_top_names[sel_p], (v > 0) ? "+" : "", v);
            zvp_ui_set_label_if_changed(s_cal_ly.lbl_top_param, tbuf);
        }
    }
    for (uint32_t i = 0u; i < ZVP_CAL_PARAM_COUNT; i++) {
        if (s_cal_ly.param_btns[i] && s_cal_ly.param_vals[i]) {
            int v = (int)rt->color_cal.params.vals[i];
            char vbuf[16];
            snprintf(vbuf, sizeof(vbuf), "%s%d", (v > 0) ? "+" : "", v);
            bool active_tile = (i == sel_p);
            zvp_ui_set_badge_checked(s_cal_ly.param_btns[i], lv_obj_get_child(s_cal_ly.param_btns[i], 0),
                                     active_tile, NULL);
            lv_obj_set_style_text_color(s_cal_ly.param_vals[i],
                                        active_tile ? ZVP_COLOR_BG_BLACK : ZVP_COLOR_WHITE, 0);
            zvp_ui_set_label_if_changed(s_cal_ly.param_vals[i], vbuf);
        }
    }
}

static void cal_sync_overlay(zvp_ui_t *ui, const zvp_runtime_t *rt, bool menu_visible, bool active)
{
    (void)ui;
    (void)rt;
    bool show_cal_layers = menu_visible && active;
    if (s_cal_ly.top_layer) {
        if (show_cal_layers) lv_obj_clear_flag(s_cal_ly.top_layer, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_cal_ly.top_layer, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_cal_ly.fine_layer) {
        if (show_cal_layers) lv_obj_clear_flag(s_cal_ly.fine_layer, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_cal_ly.fine_layer, LV_OBJ_FLAG_HIDDEN);
    }
}

const zvp_ui_page_ops_t g_zvp_ui_page_color_cal = {
    .build             = cal_build,
    .build_layers      = cal_build_layers,
    .get_initial_focus = cal_initial_focus,
    .on_enter          = cal_on_enter,
    .handle_modal_key  = NULL,
    .on_key            = cal_on_key,
    .refresh           = cal_refresh,
    .sync_overlay      = cal_sync_overlay
};
