#include "zvp_ui_internal.h"
#include <stdio.h>
#include <string.h>

#define ZVP_SAFETY_UI_ROW_COUNT 6

typedef struct zvp_safety_ui_ctx {
    lv_obj_t *st_card;
    lv_obj_t *row_btns[ZVP_SAFETY_UI_ROW_COUNT];
    lv_obj_t *row_badges[ZVP_SAFETY_UI_ROW_COUNT];
    lv_obj_t *row_badge_lbls[ZVP_SAFETY_UI_ROW_COUNT];
    lv_obj_t *lbl_live_lens;
    lv_obj_t *lbl_eff_tv;
} zvp_safety_ui_ctx_t;

typedef struct zvp_safety_toast_ctx {
    lv_obj_t *win;
    lv_obj_t *lbl;
} zvp_safety_toast_ctx_t;

static zvp_safety_ui_ctx_t    s_saf;
static zvp_safety_toast_ctx_t s_saf_toast;

static uint8_t safety_wrap_step(uint8_t cur, size_t cnt, int delta)
{
    if (cnt == 0u) {
        return 0u;
    }
    int n = (int)cnt;
    int s = ((int)cur + delta) % n;
    if (s < 0) s += n;
    return (uint8_t)s;
}

static void trigger_safety_step(zvp_runtime_t *rt, uint32_t row_idx, int delta, const char *src)
{
    if (!rt || row_idx >= ZVP_SAFETY_UI_ROW_COUNT) return;
    switch (row_idx) {
    case 0u:
        rt->safety.preset = (zvp_safety_preset_t)safety_wrap_step(
            (uint8_t)rt->safety.preset, ZVP_SAFETY_PRESET_COUNT, delta);
        break;
    case 1u:
        rt->safety.manual_focal_idx = safety_wrap_step(
            rt->safety.manual_focal_idx, zvp_safety_focal_count(), delta);
        break;
    case 2u:
        rt->safety.mult_idx = safety_wrap_step(
            rt->safety.mult_idx, zvp_safety_mult_count(), delta);
        break;
    case 3u:
        rt->safety.crop_15x = !rt->safety.crop_15x;
        break;
    case 4u:
        rt->safety.steady_speed_idx = safety_wrap_step(
            rt->safety.steady_speed_idx, zvp_safety_speed_count(), delta);
        rt->safety.preset = ZVP_SAFETY_PRESET_STEADY;
        break;
    case 5u:
        rt->safety.action_speed_idx = safety_wrap_step(
            rt->safety.action_speed_idx, zvp_safety_speed_count(), delta);
        rt->safety.preset = ZVP_SAFETY_PRESET_ACTION;
        break;
    default:
        return;
    }
    int rc = zvp_safety_apply(&rt->safety);
    zvp_runtime_save_prefs();
    zvp_logf("ui safety row=%u delta=%d preset=%u mult=%u rc=%d src=%s",
             (unsigned)row_idx, delta,
             (unsigned)rt->safety.preset,
             (unsigned)rt->safety.mult_idx, rc, src ? src : "?");
    zvp_ui_refresh(&rt->ui);
}

static void on_safety_row_clicked(lv_event_t *e)
{
    uint32_t row_idx = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || row_idx >= ZVP_SAFETY_UI_ROW_COUNT) return;
    zvp_ui_set_focus_obj(&rt->ui, s_saf.row_btns[row_idx]);
    trigger_safety_step(rt, row_idx, 1, "touch");
}

static void on_safety_pm_clicked(lv_event_t *e)
{
    uintptr_t packed = (uintptr_t)lv_event_get_user_data(e);
    uint32_t row_idx = (uint32_t)(packed & 0xFFu);
    int delta = ((packed & 0x100u) != 0u) ? -1 : 1;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || row_idx >= ZVP_SAFETY_UI_ROW_COUNT) return;
    zvp_ui_set_focus_obj(&rt->ui, s_saf.row_btns[row_idx]);
    trigger_safety_step(rt, row_idx, delta, delta < 0 ? "touch_minus" : "touch_plus");
}

static void safety_build(zvp_ui_t *ui, lv_obj_t *page)
{
    (void)ui;
    memset(&s_saf, 0, sizeof(s_saf));

    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(page, 6, 0);
    lv_obj_set_scrollbar_mode(page, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_flag(page, LV_OBJ_FLAG_SCROLLABLE);

    /* 实时焦段/快门卡片置于滚出顶栏位置，默认不占位，向下拖拽即可手动滑出 */
    lv_obj_t *st_card = zvp_ui_create_card(page, 430, 54);
    lv_obj_set_style_pad_hor(st_card, 10, 0);
    lv_obj_set_style_pad_ver(st_card, 5, 0);
    lv_obj_set_flex_flow(st_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(st_card, 2, 0);
    s_saf.st_card = st_card;

    s_saf.lbl_live_lens = zvp_ui_make_label(st_card,
        ZVP_TR("镜头焦距: 检测中...", "Lens: Detecting...", "Ống kính: Đang kiểm tra..."),
        &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_set_width(s_saf.lbl_live_lens, 406);
    lv_label_set_long_mode(s_saf.lbl_live_lens, LV_LABEL_LONG_CLIP);

    s_saf.lbl_eff_tv = zvp_ui_make_label(st_card,
        ZVP_TR("拍照: 原厂", "Still: Stock", "Ảnh: Gốc"),
        &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_set_width(s_saf.lbl_eff_tv, 406);
    lv_label_set_long_mode(s_saf.lbl_eff_tv, LV_LABEL_LONG_CLIP);

    static const char *const k_row_titles[ZVP_SAFETY_UI_ROW_COUNT] = {
        ZVP_TR("拍照预设模式", "Still Preset", "Chế độ ảnh"),
        ZVP_TR("手动镜头焦距", "Manual Focal", "Tiêu cự tay"),
        ZVP_TR("安全倍率(5档)", "Safety Level (5)", "Mức an toàn (5)"),
        ZVP_TR("APS-C 1.5x 等效", "APS-C 1.5x Crop", "Hệ số 1.5x APS-C"),
        ZVP_TR("稳拍档快门", "Steady Speed", "Tốc độ ổn định"),
        ZVP_TR("抓拍档快门", "Action Speed", "Tốc độ bắt nét")
    };
    static const bool k_row_pm[ZVP_SAFETY_UI_ROW_COUNT] = {
        false, true, true, false, true, true
    };
    for (uint32_t i = 0u; i < ZVP_SAFETY_UI_ROW_COUNT; i++) {
        zvp_ui_make_pm_option_row(page, i, k_row_titles[i], k_row_pm[i],
                                  on_safety_row_clicked, on_safety_pm_clicked,
                                  &s_saf.row_btns[i],
                                  &s_saf.row_badges[i],
                                  &s_saf.row_badge_lbls[i]);
    }

    lv_obj_t *tip_card = zvp_ui_create_card(page, 430, 50);
    lv_obj_set_style_pad_hor(tip_card, 10, 0);
    lv_obj_set_style_pad_ver(tip_card, 6, 0);
    lv_obj_t *tip_lbl = zvp_ui_make_label(tip_card,
        ZVP_TR("提示: 下拉可查看顶部焦段；P/A且ISO=AUTO下若达ISO上限将放慢快门保曝光。",
               "Tip: Pull down for live lens info; slower shutter if ISO hits AUTO max.",
               "Mẹo: Kéo xuống để xem tiêu cự; tốc độ giảm nếu ISO chạm trần AUTO."),
        &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_set_width(tip_lbl, 406);

    lv_obj_update_layout(page);
    lv_obj_scroll_to_y(page, 60, LV_ANIM_OFF);
}

void zvp_ui_safety_toast_build(zvp_ui_t *ui, lv_obj_t *scr)
{
    (void)ui;
    memset(&s_saf_toast, 0, sizeof(s_saf_toast));

    s_saf_toast.win = lv_obj_create(scr);
    lv_obj_set_pos(s_saf_toast.win, 140, 12);
    lv_obj_set_size(s_saf_toast.win, 360, 42);
    zvp_ui_style_glass_panel(s_saf_toast.win, 10);
    lv_obj_set_style_bg_opa(s_saf_toast.win, 205, 0);
    lv_obj_set_style_border_opa(s_saf_toast.win, 220, 0);
    lv_obj_set_style_pad_hor(s_saf_toast.win, 12, 0);
    lv_obj_set_style_pad_ver(s_saf_toast.win, 4, 0);
    lv_obj_set_scrollbar_mode(s_saf_toast.win, LV_SCROLLBAR_MODE_OFF);
    lv_obj_clear_flag(s_saf_toast.win, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(s_saf_toast.win, LV_OBJ_FLAG_CLICKABLE);

    s_saf_toast.lbl = zvp_ui_make_label(s_saf_toast.win, "", &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_set_width(s_saf_toast.lbl, 332);
    lv_label_set_long_mode(s_saf_toast.lbl, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(s_saf_toast.lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(s_saf_toast.lbl);
    lv_obj_add_flag(s_saf_toast.win, LV_OBJ_FLAG_HIDDEN);
}

void zvp_ui_safety_toast_hide(zvp_ui_t *ui)
{
    (void)ui;
    if (s_saf_toast.win) {
        lv_obj_add_flag(s_saf_toast.win, LV_OBJ_FLAG_HIDDEN);
    }
}

void zvp_ui_show_safety_toast(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    if (!ui || !ui->built || !s_saf_toast.win || !s_saf_toast.lbl || !rt) {
        return;
    }
    bool show = (!rt->input.menu_visible) && (rt->safety_toast_until_ms != 0u);
    if (!show) {
        lv_obj_add_flag(s_saf_toast.win, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    const zvp_safety_shutter_ctx_t *sc = &rt->safety;
    const int ui_lang = ZVP_TR(1, 0, 2);
    char sspd[24], tbuf[96];
    zvp_ui_format_safety_frac(sc->eff_still_numer, sc->eff_still_denom, sspd, sizeof(sspd));
    if (sc->preset == ZVP_SAFETY_PRESET_OFF) {
        snprintf(tbuf, sizeof(tbuf), ZVP_TR("安全快门: 原厂关闭", "Safety Shutter: OFF", "Chớp an toàn: Tắt"));
    } else {
        snprintf(tbuf, sizeof(tbuf), ZVP_TR("安全快门: %s · %s", "Safety: %s · %s", "An toàn: %s · %s"),
                 zvp_safety_preset_label(sc->preset, ui_lang), sspd);
    }
    zvp_ui_set_label_if_changed(s_saf_toast.lbl, tbuf);
    lv_obj_clear_flag(s_saf_toast.win, LV_OBJ_FLAG_HIDDEN);
}

static lv_obj_t *safety_initial_focus(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)ui;
    (void)rt;
    return s_saf.row_btns[0];
}

static void safety_on_enter(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    if (rt && zvp_safety_poll_lens(&rt->safety)) {
        zvp_ui_refresh(ui);
    }
    if (ui->pages[ZVP_PAGE_SAFETY_SHUTTER]) {
        lv_obj_update_layout(ui->pages[ZVP_PAGE_SAFETY_SHUTTER]);
        lv_obj_scroll_to_y(ui->pages[ZVP_PAGE_SAFETY_SHUTTER], 60, LV_ANIM_OFF);
    }
}

static bool safety_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    lv_obj_t *cur = ui->focused_obj;
    int cur_idx = -1;
    for (int i = 0; i < ZVP_SAFETY_UI_ROW_COUNT; i++) {
        if (cur == s_saf.row_btns[i]) {
            cur_idx = i;
            break;
        }
    }
    if (cur_idx < 0) {
        zvp_ui_set_focus_obj(ui, s_saf.row_btns[0]);
        return true;
    }
    if (act_mask & ZVP_ACT_NAV_LEFT) {
        zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_SAFETY_SHUTTER]);
    } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
        int prev = (cur_idx + ZVP_SAFETY_UI_ROW_COUNT - 1) % ZVP_SAFETY_UI_ROW_COUNT;
        zvp_ui_set_focus_obj(ui, s_saf.row_btns[prev]);
    } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
        int next = (cur_idx + 1) % ZVP_SAFETY_UI_ROW_COUNT;
        zvp_ui_set_focus_obj(ui, s_saf.row_btns[next]);
    } else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_NAV_ENTER)) {
        trigger_safety_step(rt, (uint32_t)cur_idx, 1, "key");
    }
    return true;
}

static void safety_refresh(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)ui;
    if (!s_saf.row_btns[0]) return;

    const zvp_safety_shutter_ctx_t *sc = &rt->safety;
    const int ui_lang = ZVP_TR(1, 0, 2);
    uint16_t mf = zvp_safety_focal_at(sc->manual_focal_idx);

    if (s_saf.lbl_live_lens) {
        char lbuf[112];
        if (sc->has_electronic_lens && sc->live_focal_x10 > 0u) {
            uint32_t eq_x10 = sc->crop_15x ? ((sc->live_focal_x10 * 3u + 1u) / 2u) : sc->live_focal_x10;
            snprintf(lbuf, sizeof(lbuf),
                     ZVP_TR("镜头: %u.%umm(电) -> %u.%umm (%s)",
                            "Lens: %u.%umm(E) -> %u.%umm (%s)",
                            "Ống kính: %u.%umm(E) -> %u.%umm (%s)"),
                     (unsigned)(sc->live_focal_x10 / 10u), (unsigned)(sc->live_focal_x10 % 10u),
                     (unsigned)(eq_x10 / 10u), (unsigned)(eq_x10 % 10u),
                     sc->crop_15x ? "1.5x" : "1.0x");
        } else {
            uint32_t eq_x10 = sc->crop_15x ? ((uint32_t)mf * 15u) : ((uint32_t)mf * 10u);
            snprintf(lbuf, sizeof(lbuf),
                     ZVP_TR("镜头: 无触点 -> 手动 %umm (等效 %u.%umm)",
                            "Lens: Manual %umm -> Eq %u.%umm",
                            "Ống kính: Tay %umm -> Quy đổi %u.%umm"),
                     (unsigned)mf, (unsigned)(eq_x10 / 10u), (unsigned)(eq_x10 % 10u));
        }
        zvp_ui_set_label_if_changed(s_saf.lbl_live_lens, lbuf);
    }
    if (s_saf.lbl_eff_tv) {
        char sspd[24], ebuf[96];
        zvp_ui_format_safety_frac(sc->eff_still_numer, sc->eff_still_denom, sspd, sizeof(sspd));
        snprintf(ebuf, sizeof(ebuf),
                 ZVP_TR("拍照门槛: %s (%s)",
                        "Still: %s (%s)",
                        "Ảnh: %s (%s)"),
                 (sc->preset == ZVP_SAFETY_PRESET_OFF) ? ZVP_TR("原厂", "Stock", "Gốc") : sspd,
                 zvp_safety_preset_label(sc->preset, ui_lang));
        zvp_ui_set_label_if_changed(s_saf.lbl_eff_tv, ebuf);
    }

    char vbuf[32];
    zvp_ui_set_badge_checked(s_saf.row_badges[0], s_saf.row_badge_lbls[0],
                             sc->preset != ZVP_SAFETY_PRESET_OFF,
                             zvp_safety_preset_label(sc->preset, ui_lang));
    snprintf(vbuf, sizeof(vbuf), "%umm", (unsigned)mf);
    zvp_ui_set_badge_checked(s_saf.row_badges[1], s_saf.row_badge_lbls[1],
                             !sc->has_electronic_lens && sc->preset == ZVP_SAFETY_PRESET_AUTO_LENS, vbuf);
    zvp_ui_set_badge_checked(s_saf.row_badges[2], s_saf.row_badge_lbls[2],
                             sc->mult_idx != 2u,
                             zvp_safety_mult_label(sc->mult_idx, ui_lang));
    zvp_ui_set_badge_checked(s_saf.row_badges[3], s_saf.row_badge_lbls[3],
                             sc->crop_15x, sc->crop_15x ? "1.5x" : "1.0x");
    const zvp_safety_speed_item_t *st_sp = zvp_safety_speed_at(sc->steady_speed_idx);
    zvp_ui_set_badge_checked(s_saf.row_badges[4], s_saf.row_badge_lbls[4],
                             sc->preset == ZVP_SAFETY_PRESET_STEADY,
                             st_sp ? st_sp->label : "--");
    const zvp_safety_speed_item_t *ac_sp = zvp_safety_speed_at(sc->action_speed_idx);
    zvp_ui_set_badge_checked(s_saf.row_badges[5], s_saf.row_badge_lbls[5],
                             sc->preset == ZVP_SAFETY_PRESET_ACTION,
                             ac_sp ? ac_sp->label : "--");
}

const zvp_ui_page_ops_t g_zvp_ui_page_safety = {
    .build             = safety_build,
    .build_layers      = NULL,
    .get_initial_focus = safety_initial_focus,
    .on_enter          = safety_on_enter,
    .handle_modal_key  = NULL,
    .on_key            = safety_on_key,
    .refresh           = safety_refresh,
    .sync_overlay      = NULL
};
