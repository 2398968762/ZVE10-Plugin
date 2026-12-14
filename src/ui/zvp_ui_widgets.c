#include "zvp_ui_internal.h"
#include <stdio.h>
#include <string.h>

void zvp_ui_style_glass_panel(lv_obj_t *obj, int32_t radius)
{
    lv_obj_set_style_bg_color(obj, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(obj, ZVP_OPA_PANEL_BG, 0);
    lv_obj_set_style_border_color(obj, ZVP_COLOR_WHITE, 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_border_opa(obj, ZVP_OPA_BORDER_NORM, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_shadow_width(obj, 0, 0);
}

void zvp_ui_style_mono_btn(lv_obj_t *btn)
{
    lv_obj_set_style_bg_color(btn, ZVP_COLOR_WHITE, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(btn, ZVP_OPA_BTN_IDLE, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(btn, ZVP_COLOR_WHITE, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(btn, 1, LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(btn, ZVP_OPA_BORDER_NORM, LV_STATE_DEFAULT);
    lv_obj_set_style_radius(btn, 8, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(btn, 0, LV_STATE_DEFAULT);

    /* 按下瞬时反馈（防止 theme_simple 残留灰色覆盖） */
    lv_obj_set_style_bg_color(btn, ZVP_COLOR_WHITE, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, ZVP_OPA_BTN_ACTIVE, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(btn, ZVP_COLOR_WHITE, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn, 2, LV_STATE_PRESSED);

    /* 焦点高对比纯白 3px 粗框（不改动背景透明度，消除先灰后白误解） */
    lv_obj_set_style_border_color(btn, ZVP_COLOR_WHITE, LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(btn, 3, LV_STATE_FOCUSED);
    lv_obj_set_style_border_opa(btn, ZVP_OPA_BORDER_FOCUS, LV_STATE_FOCUSED);
    lv_obj_set_style_border_color(btn, ZVP_COLOR_WHITE, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_border_width(btn, 3, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_border_opa(btn, ZVP_OPA_BORDER_FOCUS, LV_STATE_FOCUS_KEY);

    /* 激活/选中反色高对比 */
    lv_obj_set_style_bg_color(btn, ZVP_COLOR_WHITE, LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_STATE_CHECKED);
    lv_obj_set_style_text_color(btn, ZVP_COLOR_BG_BLACK, LV_STATE_CHECKED);
}

void zvp_ui_style_action_card(lv_obj_t *card)
{
    lv_obj_set_style_bg_color(card, ZVP_COLOR_BG_BLACK, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(card, ZVP_OPA_CARD_BG, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(card, ZVP_COLOR_WHITE, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(card, 1, LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(card, 90, LV_STATE_DEFAULT);
    lv_obj_set_style_radius(card, 8, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(card, 0, LV_STATE_DEFAULT);
    lv_obj_set_style_pad_hor(card, 14, LV_STATE_DEFAULT);
    lv_obj_set_style_pad_ver(card, 10, LV_STATE_DEFAULT);

    lv_obj_set_style_bg_color(card, ZVP_COLOR_BG_BLACK, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(card, 128, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(card, ZVP_COLOR_WHITE, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(card, 2, LV_STATE_PRESSED);

    /* 焦点仅保留纯白 3px 边框 */
    lv_obj_set_style_border_color(card, ZVP_COLOR_WHITE, LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(card, 3, LV_STATE_FOCUSED);
    lv_obj_set_style_border_opa(card, ZVP_OPA_BORDER_FOCUS, LV_STATE_FOCUSED);
    lv_obj_set_style_border_color(card, ZVP_COLOR_WHITE, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_border_width(card, 3, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_border_opa(card, ZVP_OPA_BORDER_FOCUS, LV_STATE_FOCUS_KEY);
}

void zvp_ui_style_fine_tile(lv_obj_t *obj)
{
    /* 独立浮块内部采用一/二级面板(48%黑)+按钮(14%白)复合等价背景 rgba(65,65,65,0.55)，无整体大外框 */
    lv_obj_set_style_bg_color(obj, lv_color_hex(0x414141), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(obj, 141, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(obj, ZVP_COLOR_WHITE, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(obj, 1, LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(obj, ZVP_OPA_BORDER_NORM, LV_STATE_DEFAULT);
    lv_obj_set_style_radius(obj, 6, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(obj, 0, LV_STATE_DEFAULT);

    lv_obj_set_style_bg_color(obj, ZVP_COLOR_WHITE, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(obj, ZVP_OPA_BTN_ACTIVE, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(obj, ZVP_COLOR_WHITE, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(obj, 2, LV_STATE_PRESSED);

    lv_obj_set_style_border_color(obj, ZVP_COLOR_WHITE, LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(obj, 2, LV_STATE_FOCUSED);
    lv_obj_set_style_border_opa(obj, ZVP_OPA_BORDER_FOCUS, LV_STATE_FOCUSED);
    lv_obj_set_style_border_color(obj, ZVP_COLOR_WHITE, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_border_width(obj, 2, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_border_opa(obj, ZVP_OPA_BORDER_FOCUS, LV_STATE_FOCUS_KEY);
}

void zvp_ui_style_frameless_item(lv_obj_t *btn)
{
    lv_obj_remove_style_all(btn);
    lv_obj_set_style_bg_color(btn, ZVP_COLOR_WHITE, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(btn, 0, LV_STATE_DEFAULT);
    lv_obj_set_style_outline_width(btn, 0, LV_STATE_DEFAULT);
    lv_obj_set_style_radius(btn, 0, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(btn, 0, LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(btn, 0, LV_STATE_DEFAULT);

    lv_obj_set_style_bg_color(btn, ZVP_COLOR_WHITE, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, ZVP_OPA_HUD_LIGHT, LV_STATE_PRESSED);

    lv_obj_set_style_bg_color(btn, ZVP_COLOR_WHITE, LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(btn, ZVP_OPA_ITEM_ACTIVE, LV_STATE_CHECKED);

    /* 全局实体焦框：3px #FFAA00 + 1px #000000 outline (outline_pad=0) */
    lv_obj_set_style_border_color(btn, ZVP_COLOR_FOCUS_AMBER, LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(btn, 3, LV_STATE_FOCUSED);
    lv_obj_set_style_border_opa(btn, LV_OPA_COVER, LV_STATE_FOCUSED);
    lv_obj_set_style_border_side(btn, LV_BORDER_SIDE_FULL, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_color(btn, ZVP_COLOR_BG_BLACK, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_width(btn, 1, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_opa(btn, LV_OPA_COVER, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_pad(btn, 0, LV_STATE_FOCUSED);

    lv_obj_set_style_border_color(btn, ZVP_COLOR_FOCUS_AMBER, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_border_width(btn, 3, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_border_opa(btn, LV_OPA_COVER, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_border_side(btn, LV_BORDER_SIDE_FULL, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_outline_color(btn, ZVP_COLOR_BG_BLACK, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_outline_width(btn, 1, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_outline_opa(btn, LV_OPA_COVER, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_outline_pad(btn, 0, LV_STATE_FOCUS_KEY);
}

lv_obj_t *zvp_ui_create_card(lv_obj_t *parent, int32_t w, int32_t h)
{
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, w, h);
    zvp_ui_style_action_card(card);
    lv_obj_set_scrollbar_mode(card, LV_SCROLLBAR_MODE_OFF);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_CLICKABLE);
    return card;
}

lv_obj_t *zvp_ui_create_click_card(lv_obj_t *parent, int32_t w, int32_t h)
{
    lv_obj_t *card = lv_button_create(parent);
    lv_obj_set_size(card, w, h);
    zvp_ui_style_action_card(card);
    lv_obj_set_scrollbar_mode(card, LV_SCROLLBAR_MODE_OFF);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    return card;
}

lv_obj_t *zvp_ui_make_label(lv_obj_t *parent, const char *txt, const lv_font_t *font, lv_color_t color)
{
    lv_obj_t *lbl = lv_label_create(parent);
    lv_label_set_text(lbl, txt);
    lv_obj_set_style_text_font(lbl, font, 0);
    lv_obj_set_style_text_color(lbl, color, 0);
    lv_obj_clear_flag(lbl, LV_OBJ_FLAG_CLICKABLE);
    return lbl;
}

lv_obj_t *zvp_ui_make_state_badge(lv_obj_t *parent, int32_t w, int32_t h, const char *init_txt, lv_obj_t **out_lbl)
{
    lv_obj_t *badge = lv_obj_create(parent);
    lv_obj_set_size(badge, w, h);
    zvp_ui_style_mono_btn(badge);
    lv_obj_set_scrollbar_mode(badge, LV_SCROLLBAR_MODE_OFF);
    lv_obj_clear_flag(badge, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(badge, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *lbl = zvp_ui_make_label(badge, init_txt, &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_center(lbl);
    if (out_lbl) {
        *out_lbl = lbl;
    }
    return badge;
}

void zvp_ui_make_pm_option_row(lv_obj_t *page,
                               uint32_t row_idx,
                               const char *title,
                               bool has_pm,
                               lv_event_cb_t row_cb,
                               lv_event_cb_t pm_cb,
                               lv_obj_t **out_btn,
                               lv_obj_t **out_badge,
                               lv_obj_t **out_badge_lbl)
{
    lv_obj_t *btn = zvp_ui_create_click_card(page, 430, 50);
    lv_obj_set_style_pad_hor(btn, 10, 0);
    lv_obj_set_style_pad_ver(btn, 4, 0);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(btn, row_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)row_idx);

    lv_obj_t *lbl = zvp_ui_make_label(btn, title, &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_set_width(lbl, has_pm ? 198 : 244);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_CLIP);

    if (has_pm) {
        lv_obj_t *ctrl = lv_obj_create(btn);
        lv_obj_remove_style_all(ctrl);
        lv_obj_set_size(ctrl, 198, 38);
        lv_obj_set_flex_flow(ctrl, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(ctrl, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(ctrl, 5, 0);
        lv_obj_clear_flag(ctrl, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(ctrl, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *bm = lv_button_create(ctrl);
        lv_obj_set_size(bm, 38, 36);
        zvp_ui_style_mono_btn(bm);
        lv_obj_set_style_radius(bm, 6, 0);
        lv_obj_add_event_cb(bm, pm_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)(0x100u | row_idx));
        lv_obj_t *lm = zvp_ui_make_label(bm, "-", &zvp_font_zh20, ZVP_COLOR_WHITE);
        lv_obj_center(lm);

        lv_obj_t *badge = zvp_ui_make_state_badge(ctrl, 102, 36, "--", out_badge_lbl);
        lv_obj_set_style_radius(badge, 6, 0);
        lv_obj_clear_flag(badge, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t *bp = lv_button_create(ctrl);
        lv_obj_set_size(bp, 38, 36);
        zvp_ui_style_mono_btn(bp);
        lv_obj_set_style_radius(bp, 6, 0);
        lv_obj_add_event_cb(bp, pm_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)row_idx);
        lv_obj_t *lp = zvp_ui_make_label(bp, "+", &zvp_font_zh20, ZVP_COLOR_WHITE);
        lv_obj_center(lp);

        *out_badge = badge;
    } else {
        lv_obj_t *badge = zvp_ui_make_state_badge(btn, 152, 36, "--", out_badge_lbl);
        lv_obj_set_style_radius(badge, 6, 0);
        lv_obj_clear_flag(badge, LV_OBJ_FLAG_CLICKABLE);
        *out_badge = badge;
    }
    *out_btn = btn;
}

void zvp_ui_set_label_if_changed(lv_obj_t *lbl, const char *txt)
{
    if (!lbl || !txt) {
        return;
    }
    const char *cur = lv_label_get_text(lbl);
    if (cur && strcmp(cur, txt) == 0) {
        return;
    }
    lv_label_set_text(lbl, txt);
}

void zvp_ui_set_badge_checked(lv_obj_t *badge, lv_obj_t *lbl, bool checked, const char *txt)
{
    if (!badge || !lbl) {
        return;
    }
    bool was_checked = lv_obj_has_state(badge, LV_STATE_CHECKED);
    if (checked != was_checked) {
        if (checked) {
            lv_obj_add_state(badge, LV_STATE_CHECKED);
            lv_obj_set_style_text_color(lbl, ZVP_COLOR_BG_BLACK, 0);
        } else {
            lv_obj_clear_state(badge, LV_STATE_CHECKED);
            lv_obj_set_style_text_color(lbl, ZVP_COLOR_WHITE, 0);
        }
    }
    if (txt) {
        zvp_ui_set_label_if_changed(lbl, txt);
    }
}

void zvp_ui_set_focus_obj(zvp_ui_t *ui, lv_obj_t *target)
{
    if (!ui || !ui->built) {
        return;
    }
    if (ui->focused_obj && ui->focused_obj != target) {
        lv_obj_clear_state(ui->focused_obj, LV_STATE_FOCUSED);
    }
    ui->focused_obj = target;
    if (target) {
        lv_obj_add_state(target, LV_STATE_FOCUSED);
        lv_obj_t *parent = lv_obj_get_parent(target);
        if (parent && lv_obj_has_flag(parent, LV_OBJ_FLAG_SCROLLABLE)) {
            lv_obj_scroll_to_view(target, LV_ANIM_OFF);
        } else if (parent && ui->pages[ZVP_PAGE_SETTINGS] &&
                   lv_obj_get_parent(parent) == ui->pages[ZVP_PAGE_SETTINGS]) {
            lv_obj_scroll_to_view(parent, LV_ANIM_OFF);
        }
        if (ui->input_group && lv_obj_get_group(target) == ui->input_group) {
            lv_group_focus_obj(target);
        }
    }
}

void zvp_ui_format_safety_frac(uint32_t numer, uint32_t denom, char *out, size_t out_sz)
{
    if (!out || out_sz == 0u) return;
    if (denom == 0u) {
        snprintf(out, out_sz, "--");
    } else if (denom == 1u) {
        snprintf(out, out_sz, "%us", (unsigned)numer);
    } else {
        snprintf(out, out_sz, "%u/%us", (unsigned)numer, (unsigned)denom);
    }
}
