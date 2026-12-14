#include "zvp_ui_internal.h"
#include <stdio.h>
#include <string.h>

typedef struct zvp_craw_ui_ctx {
    lv_obj_t *btn_craw_mode;
    lv_obj_t *badge_craw_mode;
    lv_obj_t *lbl_craw_mode_badge;
    lv_obj_t *lbl_craw_mode_desc;
    lv_obj_t *btn_craw_pool;
    lv_obj_t *lbl_craw_pool;
    lv_obj_t *btn_craw_snap;
    lv_obj_t *lbl_craw_snap;
    lv_obj_t *btn_craw_uninstall;
    lv_obj_t *lbl_craw_uninstall;
    lv_obj_t *lbl_craw_telem_1;
    lv_obj_t *lbl_craw_telem_2;
    lv_obj_t *lbl_craw_telem_usb;
    lv_obj_t *btn_ssd_host_probe;
    lv_obj_t *badge_ssd_host_probe;
    lv_obj_t *lbl_ssd_host_probe_badge;
} zvp_craw_ui_ctx_t;

static zvp_craw_ui_ctx_t s_craw;

static void trigger_craw_cycle_mode(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    zvp_logf("ui craw cycle begin: mode=%u src=%s",
             (unsigned)rt->craw.mode, src ? src : "?");
    int rc = zvp_craw_cycle_mode(&rt->craw);
    zvp_logf("ui craw cycle -> mode=%u rc=%d msg=%s src=%s",
             (unsigned)rt->craw.mode, rc, rt->craw.status_msg, src ? src : "?");
    zvp_ui_refresh(&rt->ui);
}

static void trigger_craw_pool_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    int rc = 0;
    if (rt->craw.pool_allocated) {
        if (rt->craw.mode == ZVP_CRAW_LIRO_ARM_2K || rt->craw.mode == ZVP_CRAW_LIRO_RAW_W0) {
            (void)zvp_craw_set_mode(&rt->craw, ZVP_CRAW_LIRO_SPY_ONLY);
        }
        zvp_craw_free_pool(&rt->craw);
    } else {
        rc = zvp_craw_alloc_pool(&rt->craw);
    }
    zvp_logf("ui craw pool -> alloc=%d rc=%d msg=%s src=%s",
             rt->craw.pool_allocated ? 1 : 0, rc, rt->craw.status_msg, src ? src : "?");
    zvp_ui_refresh(&rt->ui);
}

static void trigger_craw_snap(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    int rc = zvp_craw_dump_test_snapshot(&rt->craw);
    zvp_logf("ui craw snap -> rc=%d msg=%s src=%s",
             rc, rt->craw.status_msg, src ? src : "?");
    zvp_ui_refresh(&rt->ui);
}

static void trigger_craw_uninstall(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    (void)zvp_craw_shutdown(&rt->craw);
    zvp_logf("ui craw shutdown -> msg=%s src=%s", rt->craw.status_msg, src ? src : "?");
    zvp_ui_refresh(&rt->ui);
}

static void trigger_ssd_host_probe(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    zvp_logf("ui ssd host probe begin src=%s", src ? src : "?");
    int rc = zvp_usb_host_run_probe(&rt->usb_host_probe, rt->craw.ops.log_msg);
    zvp_logf("ui ssd host probe -> rc=%d msg=%s log=%s src=%s",
             rc, rt->usb_host_probe.status_line, rt->usb_host_probe.log_path, src ? src : "?");
    zvp_ui_refresh(&rt->ui);
}

static void on_craw_mode_focus_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
}

static void on_craw_mode_badge_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_craw.btn_craw_mode);
    trigger_craw_cycle_mode(rt, "touch_badge");
}

static void on_craw_pool_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
    trigger_craw_pool_toggle(rt, "touch");
}

static void on_craw_snap_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
    trigger_craw_snap(rt, "touch");
}

static void on_craw_uninstall_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
    trigger_craw_uninstall(rt, "touch");
}

static void on_ssd_host_probe_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
    trigger_ssd_host_probe(rt, "touch");
}

static lv_obj_t *make_craw_action_btn(lv_obj_t *parent, const char *title,
                                      const char *init_sub, lv_obj_t **out_sub)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_size(btn, 128, 88);
    zvp_ui_style_mono_btn(btn);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(btn, 4, 0);

    zvp_ui_make_label(btn, title, &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_t *sub = zvp_ui_make_label(btn, init_sub, &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    if (out_sub) {
        *out_sub = sub;
    }
    return btn;
}

static void craw_build(zvp_ui_t *ui, lv_obj_t *page)
{
    (void)ui;
    memset(&s_craw, 0, sizeof(s_craw));

    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(page, 7, 0);

    /* 1. 2K cRAW 模式总开关卡片 (430x84) */
    s_craw.btn_craw_mode = zvp_ui_create_click_card(page, 430, 84);
    lv_obj_set_flex_flow(s_craw.btn_craw_mode, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_craw.btn_craw_mode, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(s_craw.btn_craw_mode, on_craw_mode_focus_clicked, LV_EVENT_CLICKED, NULL);

    lv_obj_t *txt_box = lv_obj_create(s_craw.btn_craw_mode);
    lv_obj_remove_style_all(txt_box);
    lv_obj_set_size(txt_box, 274, 66);
    lv_obj_set_flex_flow(txt_box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(txt_box, 4, 0);
    lv_obj_clear_flag(txt_box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(txt_box, LV_OBJ_FLAG_SCROLLABLE);
    zvp_ui_make_label(txt_box, ZVP_TR("2K cRAW 纯内存", "2K cRAW In-Memory", "2K cRAW trong RAM"), &zvp_font_zh24, ZVP_COLOR_WHITE);
    s_craw.lbl_craw_mode_desc = zvp_ui_make_label(txt_box, ZVP_TR("未挂载 · 原厂流程", "Unmounted · Stock Flow", "Chưa nạp · Chế độ gốc"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);

    s_craw.badge_craw_mode = zvp_ui_make_state_badge(s_craw.btn_craw_mode, 114, 52, ZVP_TR("旁路", "Bypass", "Bỏ qua"), &s_craw.lbl_craw_mode_badge);
    lv_obj_add_flag(s_craw.badge_craw_mode, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_craw.badge_craw_mode, on_craw_mode_badge_clicked, LV_EVENT_CLICKED, NULL);

    /* 2. 三联操作按钮卡片 (430x102) */
    lv_obj_t *act_card = zvp_ui_create_card(page, 430, 102);
    lv_obj_set_style_pad_ver(act_card, 7, 0);
    lv_obj_t *act_row = lv_obj_create(act_card);
    lv_obj_remove_style_all(act_row);
    lv_obj_set_size(act_row, 402, 88);
    lv_obj_set_flex_flow(act_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(act_row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(act_row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(act_row, LV_OBJ_FLAG_SCROLLABLE);

    s_craw.btn_craw_pool = make_craw_action_btn(act_row, ZVP_TR("DMM 缓冲", "DMM Pool", "Bộ nhớ DMM"), ZVP_TR("未分配", "Unalloc", "Chưa cấp"), &s_craw.lbl_craw_pool);
    lv_obj_add_event_cb(s_craw.btn_craw_pool, on_craw_pool_clicked, LV_EVENT_CLICKED, NULL);

    s_craw.btn_craw_snap = make_craw_action_btn(act_row, ZVP_TR("写卡快照", "Snapshot", "Chụp mẫu"), ZVP_TR("8MiB直写", "8MiB Direct", "Ghi 8MiB"), &s_craw.lbl_craw_snap);
    lv_obj_add_event_cb(s_craw.btn_craw_snap, on_craw_snap_clicked, LV_EVENT_CLICKED, NULL);

    s_craw.btn_craw_uninstall = make_craw_action_btn(act_row, ZVP_TR("安全卸载", "Uninstall", "Gỡ"), ZVP_TR("恢复原厂", "Restore", "Khôi phục"), &s_craw.lbl_craw_uninstall);
    lv_obj_add_event_cb(s_craw.btn_craw_uninstall, on_craw_uninstall_clicked, LV_EVENT_CLICKED, NULL);

    /* 2.5 Type-C SSD 直插 Host 探测快捷条 (430x52) */
    s_craw.btn_ssd_host_probe = zvp_ui_create_click_card(page, 430, 52);
    lv_obj_set_flex_flow(s_craw.btn_ssd_host_probe, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_craw.btn_ssd_host_probe, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(s_craw.btn_ssd_host_probe, on_ssd_host_probe_clicked, LV_EVENT_CLICKED, NULL);
    zvp_ui_make_label(s_craw.btn_ssd_host_probe, ZVP_TR("SSD 直插探测 (OTG Host)", "SSD Host Probe (OTG)", "Thử SSD OTG Host"), &zvp_font_zh20, ZVP_COLOR_WHITE);
    s_craw.badge_ssd_host_probe = zvp_ui_make_state_badge(s_craw.btn_ssd_host_probe, 108, 36, ZVP_TR("探测", "Probe", "Thử"), &s_craw.lbl_ssd_host_probe_badge);

    /* 3. 实时遥测与物理地址监测卡片 (430x172) */
    lv_obj_t *tel_card = zvp_ui_create_card(page, 430, 172);
    lv_obj_set_flex_flow(tel_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(tel_card, 5, 0);

    zvp_ui_make_label(tel_card, ZVP_TR("LIRO 遥测与帧槽", "LIRO Telemetry & Slots", "Thông số LIRO và ô nhớ"), &zvp_font_zh24, ZVP_COLOR_WHITE);
    s_craw.lbl_craw_telem_1 = zvp_ui_make_label(tel_card, "Rdc:0 Seq:0 Aif:0 ISR:0", &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_label_set_long_mode(s_craw.lbl_craw_telem_1, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(s_craw.lbl_craw_telem_1, 400);

    s_craw.lbl_craw_telem_2 = zvp_ui_make_label(tel_card, "1920x1088 enc=2 | SD:-- MB", &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_label_set_long_mode(s_craw.lbl_craw_telem_2, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(s_craw.lbl_craw_telem_2, 400);

    s_craw.lbl_craw_telem_usb = zvp_ui_make_label(tel_card, ZVP_TR("USB外录: 未检测到PC Remote", "USB Rec: No PC Remote", "USB Rec: Chưa có PC Remote"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_label_set_long_mode(s_craw.lbl_craw_telem_usb, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(s_craw.lbl_craw_telem_usb, 400);
}

static lv_obj_t *craw_initial_focus(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)ui;
    (void)rt;
    return s_craw.btn_craw_mode;
}

static bool craw_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    lv_obj_t *cur = ui->focused_obj;
    if (cur == s_craw.btn_craw_mode) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_2K_CRAW]);
        } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_craw.btn_craw_pool);
        } else if (act_mask & ZVP_ACT_DIAL_PREV) {
            zvp_ui_set_focus_obj(ui, s_craw.btn_ssd_host_probe);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_craw_cycle_mode(rt, "key");
        }
        return true;
    }
    if (cur == s_craw.btn_craw_pool) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_2K_CRAW]);
        } else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_craw.btn_craw_snap);
        } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_craw.btn_craw_mode);
        } else if (act_mask & ZVP_ACT_NAV_DOWN) {
            zvp_ui_set_focus_obj(ui, s_craw.btn_ssd_host_probe);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_craw_pool_toggle(rt, "key");
        }
        return true;
    }
    if (cur == s_craw.btn_craw_snap) {
        if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_craw.btn_craw_pool);
        } else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_craw.btn_craw_uninstall);
        } else if (act_mask & ZVP_ACT_NAV_UP) {
            zvp_ui_set_focus_obj(ui, s_craw.btn_craw_mode);
        } else if (act_mask & ZVP_ACT_NAV_DOWN) {
            zvp_ui_set_focus_obj(ui, s_craw.btn_ssd_host_probe);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_craw_snap(rt, "key");
        }
        return true;
    }
    if (cur == s_craw.btn_craw_uninstall) {
        if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_craw.btn_craw_snap);
        } else if (act_mask & (ZVP_ACT_DIAL_NEXT | ZVP_ACT_NAV_DOWN)) {
            zvp_ui_set_focus_obj(ui, s_craw.btn_ssd_host_probe);
        } else if (act_mask & ZVP_ACT_NAV_UP) {
            zvp_ui_set_focus_obj(ui, s_craw.btn_craw_mode);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_craw_uninstall(rt, "key");
        }
        return true;
    }
    if (cur == s_craw.btn_ssd_host_probe) {
        if (act_mask & ZVP_ACT_NAV_LEFT) {
            zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_2K_CRAW]);
        } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
            zvp_ui_set_focus_obj(ui, s_craw.btn_craw_pool);
        } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_craw.btn_craw_mode);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            trigger_ssd_host_probe(rt, "key");
        }
        return true;
    }

    zvp_ui_set_focus_obj(ui, s_craw.btn_craw_mode);
    return true;
}

static void craw_refresh(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)ui;
    if (!s_craw.btn_craw_mode) return;

    const char *badge_txt = ZVP_TR("旁路", "Bypass", "Bỏ qua");
    bool active = (rt->craw.mode != ZVP_CRAW_LIRO_BYPASS);
    if (rt->craw.mode == ZVP_CRAW_LIRO_SPY_ONLY) {
        badge_txt = ZVP_TR("观测", "Spy", "Theo dõi");
    } else if (rt->craw.mode == ZVP_CRAW_LIRO_ARM_2K) {
        badge_txt = ZVP_TR("2K接管", "2K Arm", "Bật 2K");
    } else if (rt->craw.mode == ZVP_CRAW_LIRO_RAW_W0) {
        badge_txt = "W0RAW";
    }
    zvp_ui_set_badge_checked(s_craw.badge_craw_mode, s_craw.lbl_craw_mode_badge, active, badge_txt);
    lv_label_set_text(s_craw.lbl_craw_mode_desc,
                      rt->craw.status_msg[0] ? rt->craw.status_msg : ZVP_TR("未挂载", "Unmounted", "Chưa nạp"));

    if (s_craw.lbl_craw_pool) {
        char pbuf[48];
        if (rt->craw.pool_allocated) {
            snprintf(pbuf, sizeof(pbuf), ZVP_TR("%.1fM/%u槽", "%.1fM/%u", "%.1fM/%u"),
                     (double)rt->craw.pool_total_bytes / 1048576.0,
                     (unsigned)rt->craw.total_slots);
        } else {
            snprintf(pbuf, sizeof(pbuf), "%s", ZVP_TR("未分配", "Unalloc", "Chưa cấp"));
        }
        lv_label_set_text(s_craw.lbl_craw_pool, pbuf);
    }
    if (s_craw.lbl_craw_snap) {
        char sbuf[48];
        snprintf(sbuf, sizeof(sbuf), ZVP_TR("已存 %u 帧", "Saved %u", "Đã lưu %u"), (unsigned)rt->craw.frames_written);
        lv_label_set_text(s_craw.lbl_craw_snap, sbuf);
    }
    if (s_craw.lbl_craw_telem_1) {
        char t1[128];
        snprintf(t1, sizeof(t1),
                 "Rdc:%u (%ux%u e%u) PA:%08X | Aif:%u p%u",
                 (unsigned)rt->craw.shm_snap.rdc_calls,
                 (unsigned)rt->craw.shm_snap.rdc_last_w,
                 (unsigned)rt->craw.shm_snap.rdc_last_h,
                 (unsigned)rt->craw.shm_snap.rdc_last_enc,
                 (unsigned)rt->craw.shm_snap.last_ring_pa_written,
                 (unsigned)rt->craw.shm_snap.aif_calls,
                 (unsigned)rt->craw.shm_snap.aif_last_port);
        lv_label_set_text(s_craw.lbl_craw_telem_1, t1);
    }
    if (s_craw.lbl_craw_telem_2) {
        char t2[128];
        snprintf(t2, sizeof(t2),
                 "ST:%u REC:%u DF:%u Mask:0x%x SD:%uMB",
                 (unsigned)rt->craw.shm_snap.state_calls,
                 (unsigned)rt->craw.shm_snap.rec_state,
                 (unsigned)rt->craw.shm_snap.dfe_rdcw0_calls,
                 (unsigned)rt->craw.shm_snap.hook_installed_mask,
                 (unsigned)rt->craw.free_sd_mb);
        zvp_ui_set_label_if_changed(s_craw.lbl_craw_telem_2, t2);
    }
    if (s_craw.badge_ssd_host_probe && s_craw.lbl_ssd_host_probe_badge) {
        bool found = rt->usb_host_probe.ssd_block_found;
        const char *hp_txt = !rt->usb_host_probe.probed
            ? ZVP_TR("探测", "Probe", "Thử")
            : (rt->usb_host_probe.mount_ok
                ? ZVP_TR("已挂载", "Mounted", "Đã gắn")
                : (found ? ZVP_TR("发现盘", "Found", "Có đĩa") : ZVP_TR("未认出", "None", "Không")));
        zvp_ui_set_badge_checked(s_craw.badge_ssd_host_probe, s_craw.lbl_ssd_host_probe_badge, found, hp_txt);
    }
    if (s_craw.lbl_craw_telem_usb) {
        char t3[160];
        bool hi = false;
        if (rt->usb_host_probe.probed) {
#if defined(ZVP_LANG_EN)
            const int hp_lang = 1;
#elif defined(ZVP_LANG_VI)
            const int hp_lang = 2;
#else
            const int hp_lang = 0;
#endif
            (void)zvp_usb_host_format_summary(&rt->usb_host_probe, hp_lang, t3, sizeof(t3));
            hi = rt->usb_host_probe.ssd_block_found;
        } else if (!rt->usb_rec.hooks_installed) {
            snprintf(t3, sizeof(t3), "%s",
                     ZVP_TR("USB外录: 未检测到PC Remote",
                            "USB Rec: No PC Remote",
                            "USB Rec: Chưa có PC Remote"));
        } else if (!rt->usb_rec.stream_active) {
            snprintf(t3, sizeof(t3),
                     ZVP_TR("USB外录: 已挂载 DMA:%.1fM (等采集脚本)",
                            "USB Rec: Hooked DMA:%.1fM (Idle)",
                            "USB Rec: Đã nối DMA:%.1fM (Chờ)"),
                     (double)rt->usb_rec.dma_size / 1048576.0);
        } else {
            snprintf(t3, sizeof(t3),
                     ZVP_TR("USB推流中: %.1fMB | 请求:%u | 丢:%u",
                            "USB Live: %.1fMB | Req:%u | Drop:%u",
                            "USB Live: %.1fMB | Req:%u | Mất:%u"),
                     (double)rt->usb_rec.total_bytes_pushed / 1048576.0,
                     (unsigned)rt->usb_rec.pull_calls,
                     (unsigned)rt->craw.shm_snap.drop_seq);
            hi = true;
        }
        zvp_ui_set_label_if_changed(s_craw.lbl_craw_telem_usb, t3);
        lv_obj_set_style_text_color(s_craw.lbl_craw_telem_usb,
                                    hi ? ZVP_COLOR_WHITE : ZVP_COLOR_TEXT_SUB,
                                    0);
    }
}

const zvp_ui_page_ops_t g_zvp_ui_page_craw = {
    .build             = craw_build,
    .build_layers      = NULL,
    .get_initial_focus = craw_initial_focus,
    .on_enter          = NULL,
    .handle_modal_key  = NULL,
    .on_key            = craw_on_key,
    .refresh           = craw_refresh,
    .sync_overlay      = NULL
};
