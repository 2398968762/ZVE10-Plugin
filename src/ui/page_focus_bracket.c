#include "zvp_ui_internal.h"
#include <stdio.h>
#include <string.h>

#define ZVP_FB_UI_ROW_COUNT 8

typedef struct zvp_fb_ui_ctx {
    lv_obj_t *st_card;
    lv_obj_t *lbl_lens;
    lv_obj_t *lbl_status;
    lv_obj_t *row_btns[ZVP_FB_UI_ROW_COUNT];
    lv_obj_t *row_badges[ZVP_FB_UI_ROW_COUNT];
    lv_obj_t *row_badge_lbls[ZVP_FB_UI_ROW_COUNT];
} zvp_fb_ui_ctx_t;

static zvp_fb_ui_ctx_t s_fb;

static void trigger_fb_step(zvp_runtime_t *rt, uint32_t row_idx, int delta, const char *src)
{
    if (!rt || row_idx >= ZVP_FB_UI_ROW_COUNT) {
        return;
    }
    uint64_t now = zvp_monotonic_ms();
    zvp_fb_ctx_t *fb = &rt->fb;

    if (row_idx == 0u) {
        if (zvp_fb_is_running(fb)) {
            (void)zvp_fb_stop(fb, false, ZVP_FB_ERR_NONE);
        } else {
            zvp_fb_ack_finished(fb);
            (void)zvp_fb_start(fb, now);
            /* 原厂式包围要看着画面拍：启动后自动收起菜单，回到纯取景。
             * 拍完不自动弹回，避免打断用户继续取景。 */
            if (zvp_fb_is_running(fb)) {
                rt->input.menu_visible = false;
            }
        }
        zvp_logf("[fb] ui toggle running=%d state=%s src=%s",
                 zvp_fb_is_running(fb) ? 1 : 0, zvp_fb_state_name(fb->state), src ? src : "?");
        zvp_ui_refresh(&rt->ui);
        zvp_ui_sync_overlay(&rt->ui);
        return;
    }

    if (zvp_fb_is_running(fb)) {
        return;
    }

    zvp_fb_config_t cfg = fb->cfg;
    switch (row_idx) {
    case 1u: { /* 增量档位 (1..10) */
        int v = (int)cfg.step_size + delta;
        if (v < (int)ZVP_FB_STEP_MIN) v = (int)ZVP_FB_STEP_MAX;
        if (v > (int)ZVP_FB_STEP_MAX) v = (int)ZVP_FB_STEP_MIN;
        cfg.step_size = (uint8_t)v;
        zvp_fb_set_config(fb, &cfg);
        break;
    }
    case 2u: { /* 拍摄张数 (2..299) */
        int v = (int)cfg.shot_count + delta;
        if (v < (int)ZVP_FB_SHOTS_MIN) v = (int)ZVP_FB_SHOTS_MAX;
        if (v > (int)ZVP_FB_SHOTS_MAX) v = (int)ZVP_FB_SHOTS_MIN;
        cfg.shot_count = (uint16_t)v;
        zvp_fb_set_config(fb, &cfg);
        break;
    }
    case 3u: /* 包围顺序 0→+ / 0→-→+ */
        cfg.order = (cfg.order == ZVP_FB_ORDER_0_MINUS_PLUS)
                  ? ZVP_FB_ORDER_0_TO_PLUS : ZVP_FB_ORDER_0_MINUS_PLUS;
        zvp_fb_set_config(fb, &cfg);
        break;
    case 4u: { /* 稳定延时 (100..2000ms, 步进 100ms) */
        int v = (int)cfg.settle_ms + delta * 100;
        if (v < (int)ZVP_FB_SETTLE_MIN_MS) v = (int)ZVP_FB_SETTLE_MAX_MS;
        if (v > (int)ZVP_FB_SETTLE_MAX_MS) v = (int)ZVP_FB_SETTLE_MIN_MS;
        cfg.settle_ms = (uint16_t)v;
        zvp_fb_set_config(fb, &cfg);
        break;
    }
    case 5u: /* 自动切 MF */
        cfg.auto_switch_mf = !cfg.auto_switch_mf;
        zvp_fb_set_config(fb, &cfg);
        break;
    case 6u: /* 快门方式 */
        cfg.shutter_mode = (cfg.shutter_mode == ZVP_FB_SHUTTER_INPUT_KEY)
                         ? ZVP_FB_SHUTTER_MODEL_EXEC : ZVP_FB_SHUTTER_INPUT_KEY;
        zvp_fb_set_config(fb, &cfg);
        break;
    case 7u: { /* 单步微调测试 (- = 近端 Near, + = 远端 Far) */
        zvp_fb_dir_t test_dir = (delta < 0) ? ZVP_FB_DIR_FAR_TO_NEAR : ZVP_FB_DIR_NEAR_TO_FAR;
        (void)zvp_fb_manual_step_once(fb, test_dir, now);
        zvp_ui_refresh(&rt->ui);
        return;
    }
    default:
        return;
    }
    zvp_runtime_save_prefs();
    zvp_logf("[fb] cfg row=%u step=%u shots=%u order=%d settle=%u mf=%d shutter=%d src=%s",
             (unsigned)row_idx, (unsigned)fb->cfg.step_size, (unsigned)fb->cfg.shot_count,
             (int)fb->cfg.order, (unsigned)fb->cfg.settle_ms,
             fb->cfg.auto_switch_mf ? 1 : 0, (int)fb->cfg.shutter_mode, src ? src : "?");
    zvp_ui_refresh(&rt->ui);
}

static void on_fb_row_clicked(lv_event_t *e)
{
    uint32_t row_idx = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || row_idx >= ZVP_FB_UI_ROW_COUNT) return;
    zvp_ui_set_focus_obj(&rt->ui, s_fb.row_btns[row_idx]);
    trigger_fb_step(rt, row_idx, 1, "touch");
}

static void on_fb_pm_clicked(lv_event_t *e)
{
    uintptr_t packed = (uintptr_t)lv_event_get_user_data(e);
    uint32_t row_idx = (uint32_t)(packed & 0xFFu);
    int delta = ((packed & 0x100u) != 0u) ? -1 : 1;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || row_idx >= ZVP_FB_UI_ROW_COUNT) return;
    zvp_ui_set_focus_obj(&rt->ui, s_fb.row_btns[row_idx]);
    trigger_fb_step(rt, row_idx, delta, delta < 0 ? "touch_minus" : "touch_plus");
}

static void fb_build(zvp_ui_t *ui, lv_obj_t *page)
{
    (void)ui;
    memset(&s_fb, 0, sizeof(s_fb));

    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(page, 6, 0);
    lv_obj_set_scrollbar_mode(page, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_flag(page, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *st_card = zvp_ui_create_card(page, 430, 56);
    lv_obj_set_style_pad_hor(st_card, 10, 0);
    lv_obj_set_style_pad_ver(st_card, 5, 0);
    lv_obj_set_flex_flow(st_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(st_card, 2, 0);
    s_fb.st_card = st_card;

    s_fb.lbl_lens = zvp_ui_make_label(st_card,
        ZVP_TR("镜头: 检测中...", "Lens: Detecting...", "Ống kính: Đang kiểm tra..."),
        &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_set_width(s_fb.lbl_lens, 406);
    lv_label_set_long_mode(s_fb.lbl_lens, LV_LABEL_LONG_CLIP);

    s_fb.lbl_status = zvp_ui_make_label(st_card,
        ZVP_TR("状态: 就绪 | 0/10", "Status: Ready | 0/10", "Trạng thái: Sẵn sàng | 0/10"),
        &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_set_width(s_fb.lbl_status, 406);
    lv_label_set_long_mode(s_fb.lbl_status, LV_LABEL_LONG_CLIP);

    static const char *const k_fb_titles[ZVP_FB_UI_ROW_COUNT] = {
        ZVP_TR("对焦包围拍摄", "Focus Bracket", "Chụp bù nét"),
        ZVP_TR("增量档位", "Increment", "Mức tăng"),
        ZVP_TR("拍摄张数", "Shot Count", "Số ảnh"),
        ZVP_TR("包围顺序", "Bracket Order", "Thứ tự"),
        ZVP_TR("稳定延时", "Settle Delay", "Độ trễ ổn định"),
        ZVP_TR("自动切 MF", "Auto Switch MF", "Tự chuyển MF"),
        ZVP_TR("快门方式", "Shutter Mode", "Kieu chup"),
        ZVP_TR("单步微调 (-/+)", "Test Step (-/+)", "Thử bước (-/+)")
    };
    static const bool k_fb_pm[ZVP_FB_UI_ROW_COUNT] = {
        false, true, true, false, true, false, false, true
    };
    for (uint32_t i = 0u; i < ZVP_FB_UI_ROW_COUNT; i++) {
        zvp_ui_make_pm_option_row(page, i, k_fb_titles[i], k_fb_pm[i],
                                  on_fb_row_clicked, on_fb_pm_clicked,
                                  &s_fb.row_btns[i],
                                  &s_fb.row_badges[i],
                                  &s_fb.row_badge_lbls[i]);
    }

    lv_obj_t *tip_card = zvp_ui_create_card(page, 430, 52);
    lv_obj_set_style_pad_hor(tip_card, 10, 0);
    lv_obj_set_style_pad_ver(tip_card, 6, 0);
    lv_obj_t *tip_lbl = zvp_ui_make_label(tip_card,
        ZVP_TR("提示: 先触屏对焦到起点，再设增量与张数；0→+ 向远推进，0→-→+ 拍近/当前/远三张。",
               "Tip: Focus on the start point first, then set increment & count. 0→+ runs to far; 0→-→+ shoots near/current/far.",
               "Mẹo: Lấy nét điểm đầu, rồi đặt mức tăng & số ảnh. 0→+ chạy ra xa; 0→-→+ chụp gần/hiện tại/xa."),
        &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_set_width(tip_lbl, 406);
    lv_label_set_long_mode(tip_lbl, LV_LABEL_LONG_WRAP);
}

static lv_obj_t *fb_initial_focus(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)ui;
    (void)rt;
    return s_fb.row_btns[0];
}

static void fb_on_enter(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    if (rt && zvp_fb_poll_lens(&rt->fb, zvp_monotonic_ms())) {
        zvp_ui_refresh(ui);
    }
}

static bool fb_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    lv_obj_t *cur = ui->focused_obj;
    uint32_t vis_idx = 0u;
    bool found = false;
    for (uint32_t i = 0u; i < ZVP_FB_UI_ROW_COUNT; i++) {
        if (cur == s_fb.row_btns[i]) {
            vis_idx = i;
            found = true;
            break;
        }
    }
    if (!found) {
        zvp_ui_set_focus_obj(ui, s_fb.row_btns[0]);
        return true;
    }
    if (act_mask & ZVP_ACT_NAV_LEFT) {
        zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_FOCUS_BRACKET]);
    } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
        uint32_t prev = (vis_idx + ZVP_FB_UI_ROW_COUNT - 1u) % ZVP_FB_UI_ROW_COUNT;
        zvp_ui_set_focus_obj(ui, s_fb.row_btns[prev]);
    } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
        uint32_t next = (vis_idx + 1u) % ZVP_FB_UI_ROW_COUNT;
        zvp_ui_set_focus_obj(ui, s_fb.row_btns[next]);
    } else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_NAV_ENTER)) {
        trigger_fb_step(rt, vis_idx, 1, "key");
    }
    return true;
}

static void fb_refresh(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)ui;
    if (!s_fb.row_btns[0]) return;

    const zvp_fb_ctx_t *fb = &rt->fb;
    const bool running = zvp_fb_is_running(fb);
    if (s_fb.lbl_lens) {
        char lbuf[112];
        if (fb->lens.has_electronic_lens) {
            snprintf(lbuf, sizeof(lbuf),
                     ZVP_TR("镜头: %u.%umm(电) | mode=%d dist=%d bar=%d",
                            "Lens: %u.%umm(E) | m=%d d=%d bar=%d",
                            "Lens: %u.%umm(E) | m=%d d=%d bar=%d"),
                     (unsigned)(fb->lens.focal_x10 / 10u),
                     (unsigned)(fb->lens.focal_x10 % 10u),
                     (int)(fb->lens.focus_mode_valid ? fb->lens.focus_mode : -1),
                     (int)(fb->lens.focus_dist_valid ? fb->lens.focus_dist : -1),
                     (int)(fb->lens.mf_bar_valid ? fb->lens.mf_bar_val : -1));
        } else {
            snprintf(lbuf, sizeof(lbuf),
                     ZVP_TR("镜头: 未检测到电子AF镜头 (需E卡口自动对焦镜头)",
                            "Lens: No electronic AF lens detected",
                            "Lens: Không thấy ống kính AF điện tử"));
        }
        zvp_ui_set_label_if_changed(s_fb.lbl_lens, lbuf);
    }
    if (s_fb.lbl_status) {
        char sbuf[144];
        if (fb->state == ZVP_FB_STATE_ERROR) {
            switch (fb->last_err) {
            case ZVP_FB_ERR_IN_PLAYBACK:
                snprintf(sbuf, sizeof(sbuf), "%s",
                         ZVP_TR("错误: 请先退出回放再拍摄",
                                "Error: Exit playback first",
                                "Lỗi: Thoát xem lại trước"));
                break;
            case ZVP_FB_ERR_NO_ELECTRONIC_LENS:
                snprintf(sbuf, sizeof(sbuf), "%s",
                         ZVP_TR("错误: 未检测到电子AF镜头",
                                "Error: No electronic AF lens",
                                "Lỗi: Không thấy ống AF"));
                break;
            case ZVP_FB_ERR_FOCUS_CMD_FAILED:
                snprintf(sbuf, sizeof(sbuf),
                         ZVP_TR("错误: 对焦控制失败 (rc=%u)",
                                "Error: Focus cmd failed (rc=%u)",
                                "Lỗi: Điều khiển nét (%u)"),
                         (unsigned)fb->last_diag_rc);
                break;
            case ZVP_FB_ERR_SHUTTER_FAILED:
                snprintf(sbuf, sizeof(sbuf), "%s",
                         ZVP_TR("错误: 快门触发失败",
                                "Error: Shutter trigger failed",
                                "Lỗi: Kích hoạt chụp lỗi"));
                break;
            case ZVP_FB_ERR_CAPTURE_TIMEOUT:
                snprintf(sbuf, sizeof(sbuf),
                         ZVP_TR("错误: 等待写卡超时 (%u/%u)",
                                "Error: Capture timeout (%u/%u)",
                                "Lỗi: Quá giờ ghi ảnh (%u/%u)"),
                         (unsigned)fb->shots_done, (unsigned)fb->cfg.shot_count);
                break;
            default:
                snprintf(sbuf, sizeof(sbuf),
                         ZVP_TR("错误: err=%d (%u/%u)",
                                "Error: err=%d (%u/%u)",
                                "Lỗi: err=%d (%u/%u)"),
                         (int)fb->last_err, (unsigned)fb->shots_done,
                         (unsigned)fb->cfg.shot_count);
                break;
            }
        } else if (fb->state == ZVP_FB_STATE_DONE) {
            snprintf(sbuf, sizeof(sbuf),
                     fb->hit_limit
                         ? ZVP_TR("完成: %u/%u 张 (触及限位)",
                                  "Done: %u/%u (focus limit)",
                                  "Xong: %u/%u (giới hạn nét)")
                         : ZVP_TR("完成: 已拍 %u/%u 张",
                                  "Done: %u/%u shots",
                                  "Xong: Đã chụp %u/%u"),
                     (unsigned)fb->shots_done, (unsigned)fb->cfg.shot_count);
        } else if (fb->state == ZVP_FB_STATE_ABORTED) {
            snprintf(sbuf, sizeof(sbuf),
                     ZVP_TR("已停止: 已拍 %u/%u 张",
                            "Stopped: %u/%u shots",
                            "Đã dừng: %u/%u ảnh"),
                     (unsigned)fb->shots_done, (unsigned)fb->cfg.shot_count);
        } else if (running) {
            snprintf(sbuf, sizeof(sbuf),
                     ZVP_TR("拍摄中 %u/%u | %s",
                            "Shooting %u/%u | %s",
                            "Đang chụp %u/%u | %s"),
                     (unsigned)fb->shots_done,
                     (unsigned)fb->shots_planned,
                     zvp_fb_state_name(fb->state));
        } else if (strcmp(fb->status_msg, "step ok") == 0) {
            snprintf(sbuf, sizeof(sbuf), "%s",
                     ZVP_TR("状态: 单步微调完成",
                            "Status: Test step OK",
                            "Trạng thái: Thử bước xong"));
        } else if (strcmp(fb->status_msg, "step failed") == 0) {
            snprintf(sbuf, sizeof(sbuf),
                     ZVP_TR("状态: 单步微调失败 (rc=%u)",
                            "Status: Step failed (rc=%u)",
                            "Trạng thái: Thử bước lỗi (%u)"),
                     (unsigned)fb->last_diag_rc);
        } else if (strcmp(fb->status_msg, "limit reached") == 0) {
            snprintf(sbuf, sizeof(sbuf), "%s",
                     ZVP_TR("状态: 已到达对焦端限位",
                            "Status: Focus limit reached",
                            "Trạng thái: Đạt giới hạn nét"));
        } else if (strcmp(fb->status_msg, "no AF lens") == 0) {
            snprintf(sbuf, sizeof(sbuf), "%s",
                     ZVP_TR("状态: 未检测到电子AF镜头",
                            "Status: No electronic AF lens",
                            "Trạng thái: Không thấy ống AF"));
        } else {
            snprintf(sbuf, sizeof(sbuf),
                     ZVP_TR("状态: 就绪 | 计划 %u 张",
                            "Status: Ready | Plan %u shots",
                            "Trạng thái: Sẵn sàng | %u ảnh"),
                     (unsigned)fb->cfg.shot_count);
        }
        zvp_ui_set_label_if_changed(s_fb.lbl_status, sbuf);
    }

    char vbuf[32];
    if (running) {
        snprintf(vbuf, sizeof(vbuf), ZVP_TR("停止 %u/%u", "Stop %u/%u", "Dừng %u/%u"),
                 (unsigned)fb->shots_done, (unsigned)fb->shots_planned);
    } else {
        snprintf(vbuf, sizeof(vbuf), "%s", ZVP_TR("开始拍摄", "Start", "Bắt đầu"));
    }
    zvp_ui_set_badge_checked(s_fb.row_badges[0], s_fb.row_badge_lbls[0], running, vbuf);

    snprintf(vbuf, sizeof(vbuf), ZVP_TR("%u 档", "Lv %u", "Mức %u"), (unsigned)fb->cfg.step_size);
    zvp_ui_set_badge_checked(s_fb.row_badges[1], s_fb.row_badge_lbls[1], false, vbuf);

    snprintf(vbuf, sizeof(vbuf), ZVP_TR("%u 张", "%u", "%u ảnh"), (unsigned)fb->cfg.shot_count);
    zvp_ui_set_badge_checked(s_fb.row_badges[2], s_fb.row_badge_lbls[2], false, vbuf);

    zvp_ui_set_badge_checked(s_fb.row_badges[3], s_fb.row_badge_lbls[3],
                             fb->cfg.order == ZVP_FB_ORDER_0_MINUS_PLUS,
                             (fb->cfg.order == ZVP_FB_ORDER_0_TO_PLUS)
                             ? ZVP_TR("0→+", "0→+", "0→+")
                             : ZVP_TR("0→-→+", "0→-→+", "0→-→+"));

    snprintf(vbuf, sizeof(vbuf), "%ums", (unsigned)fb->cfg.settle_ms);
    zvp_ui_set_badge_checked(s_fb.row_badges[4], s_fb.row_badge_lbls[4], false, vbuf);

    zvp_ui_set_badge_checked(s_fb.row_badges[5], s_fb.row_badge_lbls[5],
                             fb->cfg.auto_switch_mf,
                             fb->cfg.auto_switch_mf ? ZVP_TR("开启", "ON", "Bật") : ZVP_TR("关闭", "OFF", "Tắt"));

    zvp_ui_set_badge_checked(s_fb.row_badges[6], s_fb.row_badge_lbls[6],
                             fb->cfg.shutter_mode == ZVP_FB_SHUTTER_MODEL_EXEC,
                             (fb->cfg.shutter_mode == ZVP_FB_SHUTTER_MODEL_EXEC)
                             ? ZVP_TR("遥控命令", "BT Remote", "Remote")
                             : ZVP_TR("按键注入", "Key Event", "Key Ev"));

    zvp_ui_set_badge_checked(s_fb.row_badges[7], s_fb.row_badge_lbls[7], false,
                             ZVP_TR("近 / 远", "Near/Far", "Gần/Xa"));
}

const zvp_ui_page_ops_t g_zvp_ui_page_focus_bracket = {
    .build             = fb_build,
    .build_layers      = NULL,
    .get_initial_focus = fb_initial_focus,
    .on_enter          = fb_on_enter,
    .handle_modal_key  = NULL,
    .on_key            = fb_on_key,
    .refresh           = fb_refresh,
    .sync_overlay      = NULL
};
