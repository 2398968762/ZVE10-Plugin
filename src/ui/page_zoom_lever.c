#include "zvp_ui_internal.h"
#include <stdio.h>
#include <string.h>

typedef struct zvp_zoom_page_ctx {
    lv_obj_t *btn_zoom_w_card;
    lv_obj_t *badge_zoom_w;
    lv_obj_t *lbl_zoom_w_badge;
    lv_obj_t *btn_zoom_t_card;
    lv_obj_t *badge_zoom_t;
    lv_obj_t *lbl_zoom_t_badge;
} zvp_zoom_page_ctx_t;

typedef struct zvp_zoom_drop_ctx {
    lv_obj_t *backdrop;
    lv_obj_t *win;
    lv_obj_t *lbl_title;
    lv_obj_t *list;
    lv_obj_t *btns[ZVP_ZOOM_FUNC_COUNT];
    bool      open;
    uint8_t   target; /* 0 = W 端, 1 = T 端 */
} zvp_zoom_drop_ctx_t;

static zvp_zoom_page_ctx_t s_zoom;
static zvp_zoom_drop_ctx_t s_drop;

static bool zoom_func_visible(zvp_zoom_func_t func)
{
#if !ZVP_FEAT_SAFETY_SHUTTER
    if (func == ZVP_ZOOM_FUNC_SAFETY_SHUTTER) {
        return false;
    }
#endif
    return (uint32_t)func < (uint32_t)ZVP_ZOOM_FUNC_COUNT;
}

static const char *zoom_func_ui_label(zvp_zoom_func_t func)
{
    return zvp_zoom_func_label(func, ZVP_TR(ZVP_LABEL_ZH, ZVP_LABEL_EN, ZVP_LABEL_VI));
}

static void sync_zoom_drop_popup(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    if (!ui || !rt) return;
    bool open = s_drop.open && (ui->active_page == ZVP_PAGE_ZOOM_LEVER);
    if (!open) {
        s_drop.open = false;
    }
    if (s_drop.backdrop) {
        if (open) {
            lv_obj_clear_flag(s_drop.backdrop, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(s_drop.backdrop, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (!open) return;

    bool is_w = (s_drop.target == 0u);
    if (s_drop.lbl_title) {
        lv_label_set_text(s_drop.lbl_title,
                          is_w ? ZVP_TR("变焦拨杆 W 端功能", "Zoom Lever W Function", "Chức năng cần zoom W")
                               : ZVP_TR("变焦拨杆 T 端功能", "Zoom Lever T Function", "Chức năng cần zoom T"));
    }
    zvp_zoom_func_t cur_func = is_w ? rt->input.zoom_w_func : rt->input.zoom_t_func;
    for (uint32_t i = 0u; i < ZVP_ZOOM_FUNC_COUNT; i++) {
        lv_obj_t *btn = s_drop.btns[i];
        if (!btn) continue;
        lv_obj_t *lbl = lv_obj_get_child(btn, 0);
        bool checked = ((zvp_zoom_func_t)i == cur_func);
        zvp_ui_set_badge_checked(btn, lbl, checked, NULL);
    }
}

static void open_zoom_drop(zvp_runtime_t *rt, uint8_t target, const char *src)
{
    if (!rt) return;
    s_drop.target = target;
    s_drop.open = true;
    sync_zoom_drop_popup(&rt->ui, rt);
    zvp_zoom_func_t cur_func = (target == 0u) ? rt->input.zoom_w_func : rt->input.zoom_t_func;
    uint32_t sel_idx = zoom_func_visible(cur_func) ? (uint32_t)cur_func : 0u;
    if (!s_drop.btns[sel_idx]) {
        sel_idx = 0u;
    }
    if (s_drop.btns[sel_idx]) {
        zvp_ui_set_focus_obj(&rt->ui, s_drop.btns[sel_idx]);
    }
    zvp_logf("ui zoom_drop open target=%u sel=%u src=%s",
             (unsigned)target, (unsigned)sel_idx, src ? src : "?");
}

static void close_zoom_drop(zvp_runtime_t *rt, bool restore_card_focus)
{
    if (!rt) return;
    uint8_t target = s_drop.target;
    s_drop.open = false;
    sync_zoom_drop_popup(&rt->ui, rt);
    if (restore_card_focus) {
        lv_obj_t *card = (target == 0u) ? s_zoom.btn_zoom_w_card : s_zoom.btn_zoom_t_card;
        if (card) {
            zvp_ui_set_focus_obj(&rt->ui, card);
        }
    }
}

static void select_zoom_drop_item(zvp_runtime_t *rt, zvp_zoom_func_t func, const char *src)
{
    if (!rt || (uint32_t)func >= ZVP_ZOOM_FUNC_COUNT) return;
    zvp_zoom_func_t w = rt->input.zoom_w_func;
    zvp_zoom_func_t t = rt->input.zoom_t_func;
    if (s_drop.target == 0u) {
        w = func;
    } else {
        t = func;
    }
    zvp_input_set_zoom_map(&rt->input, w, t);
    (void)zvp_runtime_sync_zoom_backup();
    zvp_runtime_save_prefs();
    zvp_logf("ui zoom_remap -> w=%d t=%d src=%s",
             (int)w, (int)t, src ? src : "?");
    close_zoom_drop(rt, true);
    zvp_ui_refresh(&rt->ui);
}

static void on_zoom_w_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    open_zoom_drop(rt, 0u, "touch_w");
}

static void on_zoom_t_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    open_zoom_drop(rt, 1u, "touch_t");
}

static void on_zoom_drop_backdrop_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    if (lv_event_get_user_data(e) != NULL ||
        lv_event_get_target_obj(e) == s_drop.backdrop) {
        close_zoom_drop(rt, true);
    }
}

static void on_zoom_drop_item_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    uint32_t idx = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    select_zoom_drop_item(rt, (zvp_zoom_func_t)idx, "touch_item");
}

static lv_obj_t *make_zoom_map_card(lv_obj_t *page,
                                    const char *title,
                                    lv_event_cb_t cb,
                                    lv_obj_t **out_badge,
                                    lv_obj_t **out_lbl)
{
    lv_obj_t *card = zvp_ui_create_click_card(page, 430, 74);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(card, cb, LV_EVENT_CLICKED, NULL);
    zvp_ui_make_label(card, title, &zvp_font_zh24, ZVP_COLOR_WHITE);

    lv_obj_t *badge = lv_obj_create(card);
    lv_obj_set_size(badge, 208, 44);
    zvp_ui_style_mono_btn(badge);
    lv_obj_set_style_radius(badge, 6, 0);
    lv_obj_set_scrollbar_mode(badge, LV_SCROLLBAR_MODE_OFF);
    lv_obj_clear_flag(badge, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(badge, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(badge, cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *lbl = zvp_ui_make_label(badge, "", &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_set_width(lbl, 192);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(lbl);

    if (out_badge) *out_badge = badge;
    if (out_lbl) *out_lbl = lbl;
    return card;
}

static void zoom_build(zvp_ui_t *ui, lv_obj_t *page)
{
    (void)ui;
    memset(&s_zoom, 0, sizeof(s_zoom));

    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(page, 12, 0);

    s_zoom.btn_zoom_w_card = make_zoom_map_card(page,
                                                ZVP_TR("变焦拨杆 W 端", "Zoom Lever W", "Cần zoom W"),
                                                on_zoom_w_clicked,
                                                &s_zoom.badge_zoom_w,
                                                &s_zoom.lbl_zoom_w_badge);
    s_zoom.btn_zoom_t_card = make_zoom_map_card(page,
                                                ZVP_TR("变焦拨杆 T 端", "Zoom Lever T", "Cần zoom T"),
                                                on_zoom_t_clicked,
                                                &s_zoom.badge_zoom_t,
                                                &s_zoom.lbl_zoom_t_badge);

    lv_obj_t *tip_card = zvp_ui_create_card(page, 430, 108);
    lv_obj_set_flex_flow(tip_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(tip_card, 6, 0);
    zvp_ui_make_label(tip_card,
                      ZVP_TR("拍摄自定义键重映射说明", "Custom Lever Remap Notes", "Gán chức năng cho cần zoom"),
                      &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_t *lbl_tip = zvp_ui_make_label(tip_card,
                                          ZVP_TR("拍摄态下按 W/T 拨杆将触发所选功能；\n回放界面默认保留原厂照片放大/缩略图（禁用除外）。",
                                                 "Shooting remaps W/T to selected function;\nPlayback keeps native zoom unless Disabled.", "Khi chụp, W/T dùng chức năng đã chọn.\nKhi xem lại, W/T vẫn zoom trừ khi đã tắt cần."),
                                          &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_set_width(lbl_tip, 404);
}

static void zoom_build_layers(zvp_ui_t *ui, lv_obj_t *scr)
{
    (void)ui;
    memset(&s_drop, 0, sizeof(s_drop));

    /* 变焦拨杆下拉选择浮层（置于最顶层遮罩内，支持点击外部取消） */
    s_drop.backdrop = lv_obj_create(scr);
    lv_obj_remove_style_all(s_drop.backdrop);
    lv_obj_set_pos(s_drop.backdrop, 0, 0);
    lv_obj_set_size(s_drop.backdrop, ZVP_SCREEN_WIDTH, ZVP_SCREEN_HEIGHT);
    lv_obj_set_style_bg_color(s_drop.backdrop, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(s_drop.backdrop, 120, 0);
    lv_obj_add_flag(s_drop.backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(s_drop.backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(s_drop.backdrop, on_zoom_drop_backdrop_clicked, LV_EVENT_CLICKED, NULL);

    s_drop.win = lv_obj_create(s_drop.backdrop);
    lv_obj_set_pos(s_drop.win, 148, 30);
    lv_obj_set_size(s_drop.win, 404, 420);
    zvp_ui_style_glass_panel(s_drop.win, 10);
    lv_obj_set_style_bg_opa(s_drop.win, 236, 0);
    lv_obj_set_style_border_width(s_drop.win, 2, 0);
    lv_obj_set_style_border_opa(s_drop.win, 220, 0);
    lv_obj_set_style_pad_all(s_drop.win, 10, 0);
    lv_obj_set_flex_flow(s_drop.win, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_drop.win, 8, 0);
    lv_obj_clear_flag(s_drop.win, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *zd_hdr = lv_obj_create(s_drop.win);
    lv_obj_remove_style_all(zd_hdr);
    lv_obj_set_size(zd_hdr, 380, 34);
    lv_obj_set_flex_flow(zd_hdr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(zd_hdr, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(zd_hdr, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    s_drop.lbl_title = zvp_ui_make_label(zd_hdr, ZVP_TR("变焦拨杆 W 端功能", "Zoom Lever W Function", "Chức năng cần zoom W"), &zvp_font_zh24, ZVP_COLOR_WHITE);

    lv_obj_t *zd_close = lv_button_create(zd_hdr);
    lv_obj_set_size(zd_close, 68, 30);
    zvp_ui_style_mono_btn(zd_close);
    lv_obj_add_event_cb(zd_close, on_zoom_drop_backdrop_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)1u);
    lv_obj_t *zd_close_lbl = zvp_ui_make_label(zd_close, ZVP_TR("取消", "Close", "Đóng"), &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_center(zd_close_lbl);

    s_drop.list = lv_obj_create(s_drop.win);
    lv_obj_remove_style_all(s_drop.list);
    lv_obj_set_size(s_drop.list, 380, 352);
    lv_obj_set_flex_flow(s_drop.list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_drop.list, 5, 0);
    lv_obj_set_style_bg_opa(s_drop.list, LV_OPA_TRANSP, 0);
    lv_obj_add_flag(s_drop.list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(s_drop.list, LV_DIR_VER);
    lv_obj_clear_flag(s_drop.list, LV_OBJ_FLAG_SCROLL_ELASTIC);
    lv_obj_set_scrollbar_mode(s_drop.list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_width(s_drop.list, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(s_drop.list, ZVP_COLOR_WHITE, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(s_drop.list, LV_OPA_70, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(s_drop.list, 2, LV_PART_SCROLLBAR);

    for (uint32_t i = 0u; i < ZVP_ZOOM_FUNC_COUNT; i++) {
        if (!zoom_func_visible((zvp_zoom_func_t)i)) {
            s_drop.btns[i] = NULL;
            continue;
        }
        lv_obj_t *zb = lv_button_create(s_drop.list);
        lv_obj_set_size(zb, 368, 42);
        zvp_ui_style_mono_btn(zb);
        lv_obj_set_style_radius(zb, 6, 0);
        lv_obj_set_style_pad_hor(zb, 12, 0);
        lv_obj_add_event_cb(zb, on_zoom_drop_item_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        lv_obj_t *zl = zvp_ui_make_label(zb, zoom_func_ui_label((zvp_zoom_func_t)i), &zvp_font_zh20, ZVP_COLOR_WHITE);
        lv_obj_align(zl, LV_ALIGN_LEFT_MID, 0, 0);
        s_drop.btns[i] = zb;
    }
    lv_obj_add_flag(s_drop.backdrop, LV_OBJ_FLAG_HIDDEN);
}

static lv_obj_t *zoom_initial_focus(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)ui;
    (void)rt;
    return s_zoom.btn_zoom_w_card;
}

static bool zoom_handle_modal_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    if (!s_drop.open) {
        return false;
    }
    lv_obj_t *cur = ui->focused_obj;
    int cur_idx = -1;
    for (int i = 0; i < (int)ZVP_ZOOM_FUNC_COUNT; i++) {
        if (cur == s_drop.btns[i]) {
            cur_idx = i;
            break;
        }
    }
    if (cur_idx < 0) {
        zvp_zoom_func_t sel_f = (s_drop.target == 0u) ? rt->input.zoom_w_func : rt->input.zoom_t_func;
        cur_idx = zoom_func_visible(sel_f) ? (int)sel_f : 0;
        if (!s_drop.btns[cur_idx]) {
            cur_idx = 0;
        }
        if (s_drop.btns[cur_idx]) {
            zvp_ui_set_focus_obj(ui, s_drop.btns[cur_idx]);
        }
        return true;
    }
    if (act_mask & ZVP_ACT_NAV_LEFT) {
        close_zoom_drop(rt, true);
        return true;
    }
    if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
        int prev = cur_idx;
        for (int step = 0; step < (int)ZVP_ZOOM_FUNC_COUNT; ++step) {
            prev = (prev + (int)ZVP_ZOOM_FUNC_COUNT - 1) % (int)ZVP_ZOOM_FUNC_COUNT;
            if (s_drop.btns[prev]) {
                break;
            }
        }
        if (s_drop.btns[prev]) {
            zvp_ui_set_focus_obj(ui, s_drop.btns[prev]);
        }
        return true;
    }
    if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
        int next = cur_idx;
        for (int step = 0; step < (int)ZVP_ZOOM_FUNC_COUNT; ++step) {
            next = (next + 1) % (int)ZVP_ZOOM_FUNC_COUNT;
            if (s_drop.btns[next]) {
                break;
            }
        }
        if (s_drop.btns[next]) {
            zvp_ui_set_focus_obj(ui, s_drop.btns[next]);
        }
        return true;
    }
    if (act_mask & ZVP_ACT_NAV_ENTER) {
        select_zoom_drop_item(rt, (zvp_zoom_func_t)cur_idx, "key");
        return true;
    }
    return true;
}

static bool zoom_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    lv_obj_t *cur = ui->focused_obj;
    bool is_t = (cur == s_zoom.btn_zoom_t_card);
    if (cur != s_zoom.btn_zoom_w_card && !is_t) {
        zvp_ui_set_focus_obj(ui, s_zoom.btn_zoom_w_card);
        return true;
    }
    if (act_mask & ZVP_ACT_NAV_LEFT) {
        zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_ZOOM_LEVER]);
    } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_PREV | ZVP_ACT_DIAL_NEXT)) {
        zvp_ui_set_focus_obj(ui, is_t ? s_zoom.btn_zoom_w_card : s_zoom.btn_zoom_t_card);
    } else if (act_mask & ZVP_ACT_NAV_ENTER) {
        open_zoom_drop(rt, is_t ? 1u : 0u, is_t ? "key_t" : "key_w");
    }
    return true;
}

static void zoom_refresh(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    struct {
        lv_obj_t *badge;
        lv_obj_t *lbl;
        zvp_zoom_func_t func;
    } zcards[2] = {
        { s_zoom.badge_zoom_w, s_zoom.lbl_zoom_w_badge, rt->input.zoom_w_func },
        { s_zoom.badge_zoom_t, s_zoom.lbl_zoom_t_badge, rt->input.zoom_t_func }
    };
    for (int zi = 0; zi < 2; zi++) {
        if (zcards[zi].badge && zcards[zi].lbl) {
            zvp_zoom_func_t eff_func = zoom_func_visible(zcards[zi].func)
                                           ? zcards[zi].func
                                           : ZVP_ZOOM_FUNC_STOCK;
            char zbuf[48];
            snprintf(zbuf, sizeof(zbuf), "%s ▼", zoom_func_ui_label(eff_func));
            zvp_ui_set_badge_checked(zcards[zi].badge, zcards[zi].lbl,
                                     eff_func != ZVP_ZOOM_FUNC_STOCK, zbuf);
        }
    }
    sync_zoom_drop_popup(ui, rt);
}

static void zoom_sync_overlay(zvp_ui_t *ui, const zvp_runtime_t *rt, bool menu_visible, bool active)
{
    (void)ui;
    (void)rt;
    if (!menu_visible || !active) {
        s_drop.open = false;
        if (s_drop.backdrop) {
            lv_obj_add_flag(s_drop.backdrop, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void zoom_reset_state(zvp_ui_t *ui)
{
    (void)ui;
    s_drop.open = false;
}

const zvp_ui_page_ops_t g_zvp_ui_page_zoom_lever = {
    .build             = zoom_build,
    .build_layers      = zoom_build_layers,
    .get_initial_focus = zoom_initial_focus,
    .on_enter          = NULL,
    .handle_modal_key  = zoom_handle_modal_key,
    .on_key            = zoom_on_key,
    .refresh           = zoom_refresh,
    .sync_overlay      = zoom_sync_overlay,
    .reset_state       = zoom_reset_state
};
