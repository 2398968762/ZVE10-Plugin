#include "zvp_ui_internal.h"
#include <string.h>

typedef struct zvp_settings_ui_ctx {
    lv_obj_t *btn_wifi_card;
    lv_obj_t *badge_wifi5g;
    lv_obj_t *lbl_wifi5g_badge;
    lv_obj_t *lbl_wifi_status;
    lv_obj_t *btn_c1_mode;
    lv_obj_t *badge_c1_mode;
    lv_obj_t *lbl_c1_mode;
    lv_obj_t *btn_flip_card;
    lv_obj_t *badge_auto_flip;
    lv_obj_t *lbl_auto_flip_badge;
    lv_obj_t *lbl_flip_state;
    lv_obj_t *btn_native_touch;
    lv_obj_t *badge_native_touch;
    lv_obj_t *lbl_native_touch_badge;
    lv_obj_t *lbl_native_touch_state;
    lv_obj_t *btn_palette_card;
    lv_obj_t *badge_palette;
    lv_obj_t *lbl_palette_badge;
    lv_obj_t *lbl_palette_state;
    lv_obj_t *btn_pb_focus_card;
    lv_obj_t *badge_pb_focus;
    lv_obj_t *lbl_pb_focus_badge;
    lv_obj_t *lbl_pb_focus_state;
    lv_obj_t *btn_recovery;
    lv_obj_t *lbl_recovery;
    lv_obj_t *lbl_gate_info;
} zvp_settings_ui_ctx_t;

static zvp_settings_ui_ctx_t s_set;

static void trigger_wifi5g_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    bool next = !rt->wifi.enabled;
    int rc = zvp_wifi5g_set_enabled(&rt->wifi, next);
    zvp_runtime_save_prefs();
    zvp_logf("ui wifi5g toggle -> next=%d rc=%d state=%d src=%s (tp=(%d,%d) key=0x%x)",
             next ? 1 : 0, rc, (int)rt->wifi.state, src ? src : "?",
             (int)rt->diag_last_tp_x, (int)rt->diag_last_tp_y, (unsigned)rt->diag_last_key_w0);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_c1_mode_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    zvp_c1_mode_t next = (rt->input.c1_mode == ZVP_C1_MODE_LONG_PRESS)
        ? ZVP_C1_MODE_SHORT_EXCLUSIVE
        : ZVP_C1_MODE_LONG_PRESS;
    zvp_input_set_c1_mode(&rt->input, next);
    zvp_runtime_save_prefs();
    zvp_logf("ui c1 mode -> %d src=%s (tp=(%d,%d) key=0x%x)",
             (int)next, src ? src : "?",
             (int)rt->diag_last_tp_x, (int)rt->diag_last_tp_y, (unsigned)rt->diag_last_key_w0);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_auto_flip_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    zvp_input_set_auto_flip(&rt->input, !rt->input.auto_flip);
    zvp_runtime_save_prefs();
    zvp_logf("ui auto_flip -> %d src=%s (tp=(%d,%d) key=0x%x)",
             rt->input.auto_flip ? 1 : 0, src ? src : "?",
             (int)rt->diag_last_tp_x, (int)rt->diag_last_tp_y, (unsigned)rt->diag_last_key_w0);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_native_touch_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    bool next = !rt->native_menu_touch_enabled;
    rt->native_menu_touch_enabled = next;
    if (next) {
        zvp_menu_touch_stats_t st;
        zvp_menu_touch_get_stats(&st);
        if (!st.hooks_installed) {
            zvp_menu_touch_ops_t mops;
            if (zvp_bridge_init_menu_touch_ops(&mops) == 0) {
                (void)zvp_menu_touch_init(&mops);
            }
        }
    }
    zvp_menu_touch_set_enabled(next);
    zvp_runtime_save_prefs();
    zvp_logf("ui native_menu_touch -> %d src=%s", next ? 1 : 0, src ? src : "?");
    zvp_ui_refresh(&rt->ui);
}

/* 回放对焦框总开关：关闭时立刻清框并让模块短路 SD 读头，
 * 这里同步刷新浮层，保证卡片一按下去框就消失，不用等下一次切图。 */
static void trigger_pb_focus_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    bool next = !rt->pb_focus_enabled;
    rt->pb_focus_enabled = next;
    zvp_pb_focus_set_enabled(next);
    zvp_runtime_save_prefs();
    zvp_logf("ui pb_focus -> %d src=%s (tp=(%d,%d) key=0x%x)",
             next ? 1 : 0, src ? src : "?",
             (int)rt->diag_last_tp_x, (int)rt->diag_last_tp_y, (unsigned)rt->diag_last_key_w0);
    zvp_ui_sync_overlay(&rt->ui);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_recovery(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    zvp_recovery_phase_t ph = zvp_recovery_trigger(&rt->rec, &rt->wifi, zvp_monotonic_ms());
    zvp_logf("ui recovery -> phase=%d src=%s (tp=(%d,%d) key=0x%x)",
             (int)ph, src ? src : "?",
             (int)rt->diag_last_tp_x, (int)rt->diag_last_tp_y, (unsigned)rt->diag_last_key_w0);
    zvp_ui_sync_overlay(&rt->ui);
    zvp_ui_refresh(&rt->ui);
}

static void on_wifi_card_focus_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
    zvp_logf("focus card -> wifi5g (tp=(%d,%d))",
             (int)rt->diag_last_tp_x, (int)rt->diag_last_tp_y);
}

static void on_wifi_badge_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_set.btn_wifi_card);
    trigger_wifi5g_toggle(rt, "touch");
}

static void on_c1_mode_focus_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
    zvp_logf("focus card -> c1_mode (tp=(%d,%d))",
             (int)rt->diag_last_tp_x, (int)rt->diag_last_tp_y);
}

static void on_c1_badge_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_set.btn_c1_mode);
    trigger_c1_mode_toggle(rt, "touch");
}

static void on_flip_card_focus_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
    zvp_logf("focus card -> auto_flip (tp=(%d,%d))",
             (int)rt->diag_last_tp_x, (int)rt->diag_last_tp_y);
}

static void on_flip_badge_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_set.btn_flip_card);
    trigger_auto_flip_toggle(rt, "touch");
}

static void on_native_touch_card_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
    trigger_native_touch_toggle(rt, "touch_card");
}

static void on_native_touch_badge_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_set.btn_native_touch);
    trigger_native_touch_toggle(rt, "touch_badge");
}

static void on_palette_card_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
    zvp_ui_toggle_palette(&rt->ui, "touch_card");
}

static void on_palette_badge_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_set.btn_palette_card);
    zvp_ui_toggle_palette(&rt->ui, "touch_badge");
}

static void on_pb_focus_card_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
    trigger_pb_focus_toggle(rt, "touch_card");
}

static void on_pb_focus_badge_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_set.btn_pb_focus_card);
    trigger_pb_focus_toggle(rt, "touch_badge");
}

static void on_recovery_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
    trigger_recovery(rt, "touch");
}

static void settings_build(zvp_ui_t *ui, lv_obj_t *page)
{
    (void)ui;
    memset(&s_set, 0, sizeof(s_set));

    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(page, 8, 0);
    lv_obj_set_scrollbar_mode(page, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_flag(page, LV_OBJ_FLAG_SCROLLABLE);

    /* 1. C1 唤醒按键切换整行可点大卡片 */
    s_set.btn_c1_mode = zvp_ui_create_click_card(page, 430, 78);
    lv_obj_set_flex_flow(s_set.btn_c1_mode, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_set.btn_c1_mode, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(s_set.btn_c1_mode, on_c1_mode_focus_clicked, LV_EVENT_CLICKED, NULL);
    zvp_ui_make_label(s_set.btn_c1_mode, ZVP_TR("C1 按键唤醒", "C1 Hotkey", "Phím C1"), &zvp_font_zh24, ZVP_COLOR_WHITE);

    s_set.badge_c1_mode = zvp_ui_make_state_badge(s_set.btn_c1_mode, 162, 48, ZVP_TR("短按独占", "Short", "Nhấn ngắn"), &s_set.lbl_c1_mode);
    lv_obj_add_flag(s_set.badge_c1_mode, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_set.badge_c1_mode, on_c1_badge_clicked, LV_EVENT_CLICKED, NULL);

    /* 2. 屏幕翻转自适应整行可点大卡片 */
    s_set.btn_flip_card = zvp_ui_create_click_card(page, 430, 82);
    lv_obj_set_flex_flow(s_set.btn_flip_card, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_set.btn_flip_card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(s_set.btn_flip_card, on_flip_card_focus_clicked, LV_EVENT_CLICKED, NULL);

    lv_obj_t *flip_txt = lv_obj_create(s_set.btn_flip_card);
    lv_obj_remove_style_all(flip_txt);
    lv_obj_set_size(flip_txt, 274, 60);
    lv_obj_set_flex_flow(flip_txt, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(flip_txt, 2, 0);
    lv_obj_clear_flag(flip_txt, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(flip_txt, LV_OBJ_FLAG_SCROLLABLE);
    zvp_ui_make_label(flip_txt, ZVP_TR("屏幕翻转自适应", "Auto Screen Flip", "Tự xoay màn hình"), &zvp_font_zh24, ZVP_COLOR_WHITE);
    s_set.lbl_flip_state = zvp_ui_make_label(flip_txt, ZVP_TR("自动跟随 · 正向", "Auto · Normal", "Tự động · Bình thường"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);

    s_set.badge_auto_flip = zvp_ui_make_state_badge(s_set.btn_flip_card, 114, 48, ZVP_TR("已开启", "ON", "Bật"), &s_set.lbl_auto_flip_badge);
    lv_obj_add_flag(s_set.badge_auto_flip, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_set.badge_auto_flip, on_flip_badge_clicked, LV_EVENT_CLICKED, NULL);

    /* 3. 原厂 MENU 主菜单与 Fn 菜单全界面触控 (MTF2) */
    s_set.btn_native_touch = zvp_ui_create_click_card(page, 430, 82);
    lv_obj_set_flex_flow(s_set.btn_native_touch, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_set.btn_native_touch, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(s_set.btn_native_touch, on_native_touch_card_clicked, LV_EVENT_CLICKED, NULL);

    lv_obj_t *mtf_txt = lv_obj_create(s_set.btn_native_touch);
    lv_obj_remove_style_all(mtf_txt);
    lv_obj_set_size(mtf_txt, 274, 60);
    lv_obj_set_flex_flow(mtf_txt, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(mtf_txt, 2, 0);
    lv_obj_clear_flag(mtf_txt, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(mtf_txt, LV_OBJ_FLAG_SCROLLABLE);
    zvp_ui_make_label(mtf_txt, ZVP_TR("原厂菜单/Fn触控", "Menu/Fn Touch", "Cảm ứng Menu/Fn"), &zvp_font_zh24, ZVP_COLOR_WHITE);
    s_set.lbl_native_touch_state = zvp_ui_make_label(mtf_txt, ZVP_TR("主菜单·弹窗·Fn 全触控", "Menu · Popups · Fn Touch", "Chạm menu, danh sách và Fn"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);

    s_set.badge_native_touch = zvp_ui_make_state_badge(s_set.btn_native_touch, 114, 48, ZVP_TR("已开启", "ON", "Bật"), &s_set.lbl_native_touch_badge);
    lv_obj_add_flag(s_set.badge_native_touch, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_set.badge_native_touch, on_native_touch_badge_clicked, LV_EVENT_CLICKED, NULL);

    /* 4. 取景调色盘悬浮窗总开关卡片 */
    s_set.btn_palette_card = zvp_ui_create_click_card(page, 430, 82);
    lv_obj_set_flex_flow(s_set.btn_palette_card, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_set.btn_palette_card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(s_set.btn_palette_card, on_palette_card_clicked, LV_EVENT_CLICKED, NULL);

    lv_obj_t *pal_txt = lv_obj_create(s_set.btn_palette_card);
    lv_obj_remove_style_all(pal_txt);
    lv_obj_set_size(pal_txt, 274, 60);
    lv_obj_set_flex_flow(pal_txt, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(pal_txt, 2, 0);
    lv_obj_clear_flag(pal_txt, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(pal_txt, LV_OBJ_FLAG_SCROLLABLE);
    zvp_ui_make_label(pal_txt, ZVP_TR("取景调色盘悬浮窗", "Live Color Pad", "Bảng chỉnh màu"), &zvp_font_zh24, ZVP_COLOR_WHITE);
    s_set.lbl_palette_state = zvp_ui_make_label(pal_txt, ZVP_TR("左下角常驻 · 调色盘/白平衡", "Bottom-left float · Style/WB", "Góc dưới trái · Tông/WB"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);

    s_set.badge_palette = zvp_ui_make_state_badge(s_set.btn_palette_card, 114, 48, ZVP_TR("已关闭", "OFF", "Tắt"), &s_set.lbl_palette_badge);
    lv_obj_add_flag(s_set.badge_palette, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_set.badge_palette, on_palette_badge_clicked, LV_EVENT_CLICKED, NULL);

    /* 5. 回放对焦框总开关卡片 */
    s_set.btn_pb_focus_card = zvp_ui_create_click_card(page, 430, 82);
    lv_obj_set_flex_flow(s_set.btn_pb_focus_card, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_set.btn_pb_focus_card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(s_set.btn_pb_focus_card, on_pb_focus_card_clicked, LV_EVENT_CLICKED, NULL);

    lv_obj_t *pbf_txt = lv_obj_create(s_set.btn_pb_focus_card);
    lv_obj_remove_style_all(pbf_txt);
    lv_obj_set_size(pbf_txt, 274, 60);
    lv_obj_set_flex_flow(pbf_txt, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(pbf_txt, 2, 0);
    lv_obj_clear_flag(pbf_txt, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(pbf_txt, LV_OBJ_FLAG_SCROLLABLE);
    zvp_ui_make_label(pbf_txt, ZVP_TR("回放对焦框", "Playback Focus Box", "Khung lấy nét xem lại"), &zvp_font_zh24, ZVP_COLOR_WHITE);
    s_set.lbl_pb_focus_state = zvp_ui_make_label(pbf_txt, ZVP_TR("回放单图 · 标记对焦点", "Single image · Mark focus point", "Ảnh đơn · Đánh dấu điểm nét"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);

    s_set.badge_pb_focus = zvp_ui_make_state_badge(s_set.btn_pb_focus_card, 114, 48, ZVP_TR("已开启", "ON", "Bật"), &s_set.lbl_pb_focus_badge);
    lv_obj_add_flag(s_set.badge_pb_focus, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_set.badge_pb_focus, on_pb_focus_badge_clicked, LV_EVENT_CLICKED, NULL);

    /* 6. 5GHz Wi-Fi（固定中国地区 XR76/143）开关卡片 */
    s_set.btn_wifi_card = zvp_ui_create_click_card(page, 430, 82);
    lv_obj_set_flex_flow(s_set.btn_wifi_card, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_set.btn_wifi_card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(s_set.btn_wifi_card, on_wifi_card_focus_clicked, LV_EVENT_CLICKED, NULL);

    lv_obj_t *wifi_txt = lv_obj_create(s_set.btn_wifi_card);
    lv_obj_remove_style_all(wifi_txt);
    lv_obj_set_size(wifi_txt, 274, 60);
    lv_obj_set_flex_flow(wifi_txt, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(wifi_txt, 2, 0);
    lv_obj_clear_flag(wifi_txt, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(wifi_txt, LV_OBJ_FLAG_SCROLLABLE);
    zvp_ui_make_label(wifi_txt, ZVP_TR("5GHz Wi-Fi (中国区)", "5GHz Wi-Fi (CN)", "Wi-Fi 5GHz (CN)"), &zvp_font_zh24, ZVP_COLOR_WHITE);
    s_set.lbl_wifi_status = zvp_ui_make_label(wifi_txt, ZVP_TR("待机 (原厂 2.4GHz)", "Standby (Stock 2.4GHz)", "Chờ (2.4GHz gốc)"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);

    s_set.badge_wifi5g = zvp_ui_make_state_badge(s_set.btn_wifi_card, 114, 48, ZVP_TR("已关闭", "OFF", "Tắt"), &s_set.lbl_wifi5g_badge);
    lv_obj_add_flag(s_set.badge_wifi5g, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_set.badge_wifi5g, on_wifi_badge_clicked, LV_EVENT_CLICKED, NULL);

    /* 7. 安全复位大卡片 */
    lv_obj_t *rec_card = zvp_ui_create_card(page, 430, 116);
    lv_obj_set_flex_flow(rec_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(rec_card, 6, 0);

    s_set.btn_recovery = lv_button_create(rec_card);
    lv_obj_set_size(s_set.btn_recovery, 400, 62);
    zvp_ui_style_mono_btn(s_set.btn_recovery);
    lv_obj_add_event_cb(s_set.btn_recovery, on_recovery_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *rec_btn_lbl = zvp_ui_make_label(s_set.btn_recovery, ZVP_TR("安全复位 (全量恢复默认)", "Safe Reset (Restore Defaults)", "Đặt lại về mặc định"), &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_center(rec_btn_lbl);

    s_set.lbl_recovery = zvp_ui_make_label(rec_card, ZVP_TR("就绪", "Ready", "Sẵn sàng"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);

    /* 8. 卡控熔断门禁简况与开源声明 */
    s_set.lbl_gate_info = zvp_ui_make_label(page, ZVP_TR("卡控: 已插卡激活 · B:/ZVP_OFF 可禁用", "SD Gate: Active · B:/ZVP_OFF disables", "Thẻ đang bật · B:/ZVP_OFF để tắt"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    zvp_ui_make_label(page, ZVP_TR("免费开源 · 严禁倒卖", "Free & Open Source · Not for Resale", "Mã nguồn mở miễn phí · Cấm bán lại"), &zvp_font_zh18, ZVP_COLOR_WHITE);
}

static lv_obj_t *settings_initial_focus(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)ui;
    (void)rt;
    return s_set.btn_c1_mode;
}

static bool settings_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    lv_obj_t *cur = ui->focused_obj;
    if (cur == s_set.btn_c1_mode) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_SETTINGS]);
        } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_set.btn_flip_card);
        } else if (act_mask & ZVP_ACT_DIAL_PREV) {
            zvp_ui_set_focus_obj(ui, s_set.btn_recovery);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_c1_mode_toggle(rt, "key");
        }
        return true;
    }
    if (cur == s_set.btn_flip_card) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_SETTINGS]);
        } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_set.btn_c1_mode);
        } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_set.btn_native_touch);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_auto_flip_toggle(rt, "key");
        }
        return true;
    }
    if (cur == s_set.btn_native_touch) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_SETTINGS]);
        } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_set.btn_flip_card);
        } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_set.btn_palette_card);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_native_touch_toggle(rt, "key");
        }
        return true;
    }
    if (cur == s_set.btn_palette_card) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_SETTINGS]);
        } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_set.btn_native_touch);
        } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_set.btn_pb_focus_card);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            zvp_ui_toggle_palette(ui, "key");
        }
        return true;
    }
    if (cur == s_set.btn_pb_focus_card) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_SETTINGS]);
        } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_set.btn_palette_card);
        } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_set.btn_wifi_card);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_pb_focus_toggle(rt, "key");
        }
        return true;
    }
    if (cur == s_set.btn_wifi_card) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_SETTINGS]);
        } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_set.btn_pb_focus_card);
        } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_set.btn_recovery);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_wifi5g_toggle(rt, "key");
        }
        return true;
    }
    if (cur == s_set.btn_recovery) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_SETTINGS]);
        } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_set.btn_wifi_card);
        } else if (act_mask & ZVP_ACT_DIAL_NEXT) {
            zvp_ui_set_focus_obj(ui, s_set.btn_c1_mode);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_recovery(rt, "key");
        }
        return true;
    }

    zvp_ui_set_focus_obj(ui, s_set.btn_c1_mode);
    return true;
}

static void settings_refresh(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)ui;
    if (!s_set.btn_c1_mode) return;

    /* 5GHz 状态更新（设置页卡片） */
    if (s_set.btn_wifi_card) {
        zvp_ui_set_badge_checked(s_set.badge_wifi5g, s_set.lbl_wifi5g_badge,
                                 rt->wifi.enabled, rt->wifi.enabled ? ZVP_TR("已开启", "ON", "Bật") : ZVP_TR("已关闭", "OFF", "Tắt"));
        zvp_ui_set_label_if_changed(s_set.lbl_wifi_status, rt->wifi.last_msg);
    }

    /* 设置与安全页更新 */
    bool c1_excl = (rt->input.c1_mode == ZVP_C1_MODE_SHORT_EXCLUSIVE);
    zvp_ui_set_badge_checked(s_set.badge_c1_mode, s_set.lbl_c1_mode,
                             c1_excl, c1_excl ? ZVP_TR("短按独占", "Short", "Nhấn ngắn") : ZVP_TR("长按推荐", "Hold >=.5s", "Giữ ≥0,5s"));

    zvp_ui_set_badge_checked(s_set.badge_auto_flip, s_set.lbl_auto_flip_badge,
                             rt->input.auto_flip, rt->input.auto_flip ? ZVP_TR("已开启", "ON", "Bật") : ZVP_TR("已关闭", "OFF", "Tắt"));
    lv_label_set_text(s_set.lbl_flip_state,
                      rt->input.auto_flip
                          ? (rt->input.hw_flipped ? ZVP_TR("自动跟随 · 180°", "Auto · 180°", "Tự động · 180°") : ZVP_TR("自动跟随 · 正向", "Auto · Normal", "Tự động · Bình thường"))
                          : ZVP_TR("保持正向", "Keep Normal", "Giữ nguyên"));

    if (s_set.btn_native_touch) {
        zvp_menu_touch_stats_t mtf_st;
        zvp_menu_touch_get_stats(&mtf_st);
        bool mtf_on = rt->native_menu_touch_enabled;
        zvp_ui_set_badge_checked(s_set.badge_native_touch, s_set.lbl_native_touch_badge,
                                 mtf_on, mtf_on ? ZVP_TR("已开启", "ON", "Bật") : ZVP_TR("已关闭", "OFF", "Tắt"));
        if (!mtf_on) {
            lv_label_set_text(s_set.lbl_native_touch_state, ZVP_TR("已暂停 · 保持原厂无触控菜单", "Paused · Stock menu (no touch)", "Tạm dừng · Dùng phím trên menu gốc"));
        } else if (mtf_st.hooks_installed) {
            lv_label_set_text_fmt(s_set.lbl_native_touch_state,
                                  ZVP_TR("已就绪 · 已处理 %u 次点击", "Ready · %u taps handled", "Sẵn sàng · %u lần chạm"),
                                  (unsigned)mtf_st.events_handled);
        } else {
            lv_label_set_text(s_set.lbl_native_touch_state, ZVP_TR("钩子待激活 · 检查基址/序言", "Hooks pending · Check addr", "Chờ kết nối · Kiểm tra địa chỉ"));
        }
    }

    if (s_set.btn_palette_card) {
        bool pal_on = rt->palette.enabled;
        zvp_ui_set_badge_checked(s_set.badge_palette, s_set.lbl_palette_badge,
                                 pal_on, pal_on ? ZVP_TR("已开启", "ON", "Bật") : ZVP_TR("已关闭", "OFF", "Tắt"));
        if (s_set.lbl_palette_state) {
            if (pal_on) {
                lv_label_set_text_fmt(s_set.lbl_palette_state,
                                      ZVP_TR("色(%+.1f,%+.1f) 平衡(%+.1f,%+.1f)", "S(%+.1f,%+.1f) WB(%+.1f,%+.1f)", "T(%+.1f,%+.1f) WB(%+.1f,%+.1f)"),
                                      (double)rt->palette.style_x10 / 10.0,
                                      (double)rt->palette.style_y10 / 10.0,
                                      (double)rt->palette.wb_x10 / 10.0,
                                      (double)rt->palette.wb_y10 / 10.0);
            } else {
                lv_label_set_text(s_set.lbl_palette_state,
                                  ZVP_TR("左下角常驻 · 调色盘/白平衡", "Bottom-left float · Style/WB", "Góc dưới trái · Tông/WB"));
            }
        }
    }

    if (s_set.btn_pb_focus_card) {
        bool pbf_on = rt->pb_focus_enabled;
        zvp_ui_set_badge_checked(s_set.badge_pb_focus, s_set.lbl_pb_focus_badge,
                                 pbf_on, pbf_on ? ZVP_TR("已开启", "ON", "Bật") : ZVP_TR("已关闭", "OFF", "Tắt"));
        if (s_set.lbl_pb_focus_state) {
            lv_label_set_text(s_set.lbl_pb_focus_state,
                              pbf_on
                                  ? ZVP_TR("回放单图 · 标记对焦点", "Single image · Mark focus point", "Ảnh đơn · Đánh dấu điểm nét")
                                  : ZVP_TR("已关闭 · 不读取对焦点", "OFF · Focus point not read", "Tắt · Không đọc điểm nét"));
        }
    }

    if (rt->rec.phase == ZVP_REC_ARMED) {
        lv_obj_add_state(s_set.btn_recovery, LV_STATE_CHECKED);
        lv_obj_t *lbl = lv_obj_get_child(s_set.btn_recovery, 0);
        if (lbl) lv_obj_set_style_text_color(lbl, ZVP_COLOR_BG_BLACK, 0);
    } else {
        lv_obj_clear_state(s_set.btn_recovery, LV_STATE_CHECKED);
        lv_obj_t *lbl = lv_obj_get_child(s_set.btn_recovery, 0);
        if (lbl) lv_obj_set_style_text_color(lbl, ZVP_COLOR_WHITE, 0);
    }
    zvp_ui_set_label_if_changed(s_set.lbl_recovery, rt->rec.status_text);
}

const zvp_ui_page_ops_t g_zvp_ui_page_settings = {
    .build             = settings_build,
    .build_layers      = NULL,
    .get_initial_focus = settings_initial_focus,
    .on_enter          = NULL,
    .handle_modal_key  = NULL,
    .on_key            = settings_on_key,
    .refresh           = settings_refresh,
    .sync_overlay      = NULL
};
