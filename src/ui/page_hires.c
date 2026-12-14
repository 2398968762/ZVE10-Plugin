#include "zvp_ui_internal.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

typedef struct zvp_hires_ui_ctx {
    lv_obj_t *cat_btns[4];
    lv_obj_t *cat_lbls[4];
    lv_obj_t *cat_badges[4];
    lv_obj_t *cat_badge_lbls[4];
    lv_obj_t *lbl_status;
} zvp_hires_ui_ctx_t;

typedef struct zvp_hires_modal_ctx {
    lv_obj_t *backdrop;
    lv_obj_t *win;
    lv_obj_t *lbl_title;
    lv_obj_t *btn_close;
    lv_obj_t *lbl_fps_title;
    lv_obj_t *fps_row;
    lv_obj_t *fps_btns[2];    /* 0=24p, 1=25/30p (仅全幅合并采样显示) */
    lv_obj_t *fps_lbls[2];
    lv_obj_t *depth_btns[2];  /* 0=10bit, 1=8bit */
    lv_obj_t *depth_lbls[2];
    lv_obj_t *fmt_btns[2];    /* 0=422, 1=420 */
    lv_obj_t *fmt_lbls[2];
    lv_obj_t *rate_btns[4];   /* 0=50M, 1=100M, 2=150M, 3=200M */
    lv_obj_t *rate_lbls[4];
    lv_obj_t *lbl_hint;
    lv_obj_t *btn_ok;
    lv_obj_t *lbl_ok;
    bool      open;
    uint8_t   modal_res;      /* 0=4.9K 1080p, 1=4.9K 4K, 2=全幅合并 1080p */
    uint8_t   pick_fps;       /* 0=24p, 1=25/30p */
    uint8_t   pick_depth;     /* 0=10bit, 1=8bit */
    uint8_t   pick_fmt;       /* 0=422, 1=420 */
    uint8_t   pick_rate;      /* 0=50M, 1=100M, 2=150M, 3=200M */
} zvp_hires_modal_ctx_t;

static zvp_hires_ui_ctx_t    s_hr;
static zvp_hires_modal_ctx_t s_hr_modal;

static bool hires_unpack_mode(zvp_hires_mode_t mode, uint8_t *out_res, uint8_t *out_depth, uint8_t *out_fmt, uint8_t *out_rate)
{
    uint8_t r = 0u, d = 0u, f = 0u, rt = 2u;
    switch (mode) {
    case ZVP_HIRES_MODE_49K_100M:       r = 0u; d = 0u; f = 0u; rt = 1u; break;
    case ZVP_HIRES_MODE_49K_150M:       r = 0u; d = 0u; f = 0u; rt = 2u; break;
    case ZVP_HIRES_MODE_49K_200M:       r = 0u; d = 0u; f = 0u; rt = 3u; break;
    case ZVP_HIRES_MODE_49K_8B_100M:    r = 0u; d = 1u; f = 0u; rt = 1u; break;
    case ZVP_HIRES_MODE_49K_8B_150M:    r = 0u; d = 1u; f = 0u; rt = 2u; break;
    case ZVP_HIRES_MODE_49K_8B_200M:    r = 0u; d = 1u; f = 0u; rt = 3u; break;
    case ZVP_HIRES_MODE_49K_4K_150M:    r = 1u; d = 1u; f = 1u; rt = 2u; break;
    case ZVP_HIRES_MODE_HD_8B_420_100M: r = 2u; d = 1u; f = 1u; rt = 1u; break;
    case ZVP_HIRES_MODE_HD_8B_420_150M: r = 2u; d = 1u; f = 1u; rt = 2u; break;
    case ZVP_HIRES_MODE_HD_8B_420_200M: r = 2u; d = 1u; f = 1u; rt = 3u; break;
    case ZVP_HIRES_MODE_HD_8B_422_50M:  r = 2u; d = 1u; f = 0u; rt = 0u; break;
    case ZVP_HIRES_MODE_HD_8B_422_100M: r = 2u; d = 1u; f = 0u; rt = 1u; break;
    case ZVP_HIRES_MODE_HD_8B_422_150M: r = 2u; d = 1u; f = 0u; rt = 2u; break;
    case ZVP_HIRES_MODE_HD_8B_422_200M: r = 2u; d = 1u; f = 0u; rt = 3u; break;
    case ZVP_HIRES_MODE_HD_10B_422_50M: r = 2u; d = 0u; f = 0u; rt = 0u; break;
    case ZVP_HIRES_MODE_HD_10B_422_100M:r = 2u; d = 0u; f = 0u; rt = 1u; break;
    case ZVP_HIRES_MODE_HD_10B_422_150M:r = 2u; d = 0u; f = 0u; rt = 2u; break;
    case ZVP_HIRES_MODE_HD_10B_422_200M:r = 2u; d = 0u; f = 0u; rt = 3u; break;
    default: return false;
    }
    if (out_res) *out_res = r;
    if (out_depth) *out_depth = d;
    if (out_fmt) *out_fmt = f;
    if (out_rate) *out_rate = rt;
    return true;
}

static bool hires_binning_active(const zvp_runtime_t *rt)
{
    return rt && (rt->opengate.mode == ZVP_OPENGATE_MODE_BINNING_24P ||
                  rt->opengate.mode == ZVP_OPENGATE_MODE_BINNING_30P);
}

static zvp_hires_mode_t hires_resolve_mode(uint8_t res, uint8_t depth, uint8_t fmt, uint8_t rate)
{
    if (res == 0u) {
        if (fmt != 0u || rate < 1u || rate > 3u) return ZVP_HIRES_MODE_COUNT;
        if (depth == 0u) {
            return (zvp_hires_mode_t)((rate == 1u) ? ZVP_HIRES_MODE_49K_100M :
                                      (rate == 2u) ? ZVP_HIRES_MODE_49K_150M : ZVP_HIRES_MODE_49K_200M);
        }
        if (depth == 1u) {
            return (zvp_hires_mode_t)(ZVP_HIRES_MODE_49K_8B_100M + (rate - 1u));
        }
        return ZVP_HIRES_MODE_COUNT;
    }
    if (res == 1u) {
        return (depth == 1u && fmt == 1u && rate == 2u) ? ZVP_HIRES_MODE_49K_4K_150M : ZVP_HIRES_MODE_COUNT;
    }
    if (res == 2u) {
        if (rate > 3u) return ZVP_HIRES_MODE_COUNT;
        if (depth == 1u && fmt == 1u) {
            if (rate == 0u) return ZVP_HIRES_MODE_OFF; /* 原厂 50M 8bit 4:2:0 */
            return (zvp_hires_mode_t)(ZVP_HIRES_MODE_HD_8B_420_100M + (rate - 1u));
        }
        if (depth == 1u && fmt == 0u) {
            return (zvp_hires_mode_t)(ZVP_HIRES_MODE_HD_8B_422_50M + rate);
        }
        if (depth == 0u && fmt == 0u) {
            return (zvp_hires_mode_t)(ZVP_HIRES_MODE_HD_10B_422_50M + rate);
        }
    }
    return ZVP_HIRES_MODE_COUNT;
}

static bool hires_depth_supported(uint8_t res, uint8_t d)
{
    return (res == 0u || res == 2u) ? (d <= 1u) : (d == 1u);
}

static bool hires_fmt_supported(uint8_t res, uint8_t f)
{
    if (res == 0u) return f == 0u;
    if (res == 1u) return f == 1u;
    return f <= 1u; /* res == 2 全幅合并支持 422 与 420 */
}

static bool hires_rate_supported(uint8_t res, uint8_t r)
{
    if (res == 2u) return r <= 3u;
    if (res == 0u) return r >= 1u && r <= 3u;
    return r == 2u; /* res == 1 仅 150M */
}

static void hires_style_opt_btn(lv_obj_t *btn, lv_obj_t *lbl, bool supported, bool selected, const char *txt)
{
    if (!btn || !lbl) return;
    if (txt) zvp_ui_set_label_if_changed(lbl, txt);
    if (!supported) {
        lv_obj_clear_state(btn, LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(btn, ZVP_COLOR_BG_BLACK, LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(btn, 48, LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(btn, 60, LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(lbl, lv_color_hex(0x787878), 0);
        return;
    }
    lv_obj_set_style_bg_color(btn, ZVP_COLOR_WHITE, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(btn, ZVP_OPA_BTN_IDLE, LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(btn, ZVP_OPA_BORDER_NORM, LV_STATE_DEFAULT);
    if (selected) {
        lv_obj_add_state(btn, LV_STATE_CHECKED);
        lv_obj_set_style_text_color(lbl, ZVP_COLOR_BG_BLACK, 0);
    } else {
        lv_obj_clear_state(btn, LV_STATE_CHECKED);
        lv_obj_set_style_text_color(lbl, ZVP_COLOR_WHITE, 0);
    }
}

static void hires_sync_modal_popup(zvp_ui_t *ui, const zvp_runtime_t *rt, const char *override_hint)
{
    if (!ui || !rt) return;
    bool open = s_hr_modal.open && (ui->active_page == ZVP_PAGE_1080P_OVERSAMPLE);
    if (!open && s_hr_modal.open) {
        s_hr_modal.open = false;
    }
    if (s_hr_modal.backdrop) {
        if (open) lv_obj_clear_flag(s_hr_modal.backdrop, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_hr_modal.backdrop, LV_OBJ_FLAG_HIDDEN);
    }
    if (!open) return;

    uint8_t res = (s_hr_modal.modal_res <= 2u) ? s_hr_modal.modal_res : 0u;
    bool show_fps = (res == 2u);
    if (s_hr_modal.lbl_title) {
        const char *ttl = (res == 0u) ? ZVP_TR("4.9K 超采 1080p", "4.9K -> 1080p", "4.9K -> 1080p")
                        : (res == 1u) ? ZVP_TR("4.9K 超采 4K", "4.9K -> 4K", "4.9K -> 4K")
                                      : ZVP_TR("全幅 合并采样 1080p", "Full-FOV Binning 1080p", "Gộp 3x3 1080p toàn khung");
        zvp_ui_set_label_if_changed(s_hr_modal.lbl_title, ttl);
    }
    if (s_hr_modal.lbl_fps_title) {
        if (show_fps) lv_obj_clear_flag(s_hr_modal.lbl_fps_title, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_hr_modal.lbl_fps_title, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_hr_modal.fps_row) {
        if (show_fps) lv_obj_clear_flag(s_hr_modal.fps_row, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_hr_modal.fps_row, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_hr_modal.win) {
        lv_obj_set_y(s_hr_modal.win, show_fps ? 14 : 34);
        lv_obj_set_height(s_hr_modal.win, show_fps ? 452 : 412);
    }

    static const char *const k_fps_base[2] = { "24p", "25/30p" };
    for (uint8_t i = 0u; i < 2u; i++) {
        hires_style_opt_btn(s_hr_modal.fps_btns[i], s_hr_modal.fps_lbls[i], show_fps,
                            show_fps && (s_hr_modal.pick_fps == i), k_fps_base[i]);
    }

    static const char *const k_depth_base[2] = { "10bit", "8bit" };
    static const char *const k_depth_unsup[2] = {
        ZVP_TR("10bit (未支持)", "10bit (N/A)", "10bit (N/A)"),
        ZVP_TR("8bit (未支持)", "8bit (N/A)", "8bit (N/A)")
    };
    for (uint8_t i = 0u; i < 2u; i++) {
        bool sup = hires_depth_supported(res, i);
        hires_style_opt_btn(s_hr_modal.depth_btns[i], s_hr_modal.depth_lbls[i], sup,
                            sup && (s_hr_modal.pick_depth == i),
                            sup ? k_depth_base[i] : k_depth_unsup[i]);
    }

    static const char *const k_fmt_base[2] = { "422", "420" };
    static const char *const k_fmt_unsup[2] = {
        ZVP_TR("422 (未支持)", "422 (N/A)", "422 (N/A)"),
        ZVP_TR("420 (未支持)", "420 (N/A)", "420 (N/A)")
    };
    for (uint8_t i = 0u; i < 2u; i++) {
        bool sup = hires_fmt_supported(res, i);
        hires_style_opt_btn(s_hr_modal.fmt_btns[i], s_hr_modal.fmt_lbls[i], sup,
                            sup && (s_hr_modal.pick_fmt == i),
                            sup ? k_fmt_base[i] : k_fmt_unsup[i]);
    }

    static const char *const k_rate_base[4] = { "50M", "100M", "150M", "200M" };
    static const char *const k_rate_unsup[4] = { "50M N/A", "100M N/A", "150M N/A", "200M N/A" };
    for (uint8_t i = 0u; i < 4u; i++) {
        bool sup = hires_rate_supported(res, i);
        hires_style_opt_btn(s_hr_modal.rate_btns[i], s_hr_modal.rate_lbls[i], sup,
                            sup && (s_hr_modal.pick_rate == i),
                            sup ? k_rate_base[i] : k_rate_unsup[i]);
    }

    zvp_hires_mode_t pick_mode = hires_resolve_mode(res, s_hr_modal.pick_depth, s_hr_modal.pick_fmt, s_hr_modal.pick_rate);
    bool fps_match = true;
    if (res == 2u) {
        zvp_opengate_mode_t want_og = (s_hr_modal.pick_fps == 0u)
            ? ZVP_OPENGATE_MODE_BINNING_24P : ZVP_OPENGATE_MODE_BINNING_30P;
        fps_match = (rt->opengate.mode == want_og);
    } else if (hires_binning_active(rt)) {
        fps_match = false;
    }
    bool cur_active_match = (pick_mode != ZVP_HIRES_MODE_COUNT && rt->hires.mode == pick_mode && fps_match);
    if (s_hr_modal.lbl_ok) {
        zvp_ui_set_label_if_changed(s_hr_modal.lbl_ok,
                                    cur_active_match ? ZVP_TR("确定", "OK", "Xong") : ZVP_TR("启用", "Apply", "Bật"));
    }

    if (s_hr_modal.lbl_hint) {
        if (override_hint && override_hint[0]) {
            zvp_ui_set_label_if_changed(s_hr_modal.lbl_hint, override_hint);
        } else if (pick_mode == ZVP_HIRES_MODE_COUNT) {
            zvp_ui_set_label_if_changed(s_hr_modal.lbl_hint,
                                        ZVP_TR("当前组合未支持，请切换选项 (注: 10bit 仅配 422)",
                                               "Unsupported combo (10bit requires 422)", "Tổ hợp chưa hỗ trợ"));
        } else {
            char hint[144];
            const char *pb = (s_hr_modal.pick_fmt == 1u)
                ? ZVP_TR("支持机内回放", "In-cam playback OK", "Phát trên máy OK")
                : ZVP_TR("需导出电脑回放", "PC playback only", "Xem trên PC");
            if (res == 2u) {
                snprintf(hint, sizeof(hint),
                         cur_active_match
                             ? ZVP_TR("已生效: 合并 %s %s %s %s · %s", "Active: Bin %s %s %s %s · %s", "Bật: Gộp %s %s %s %s · %s")
                             : ZVP_TR("合并: %s %s %s %s (%s) · 自动切HD", "Bin: %s %s %s %s (%s) · Auto HD", "Gộp: %s %s %s %s (%s) · HD"),
                         k_fps_base[s_hr_modal.pick_fps & 1u],
                         k_depth_base[s_hr_modal.pick_depth & 1u],
                         k_fmt_base[s_hr_modal.pick_fmt & 1u],
                         k_rate_base[s_hr_modal.pick_rate & 3u],
                         pb);
            } else {
                snprintf(hint, sizeof(hint),
                         cur_active_match
                             ? ZVP_TR("已生效: %s %s %s %s · %s", "Active: %s %s %s %s · %s", "Đang bật: %s %s %s %s · %s")
                             : ZVP_TR("预设: %s %s %s %s (%s) · 自动切4K", "Preset: %s %s %s %s (%s) · Auto 4K", "Chọn: %s %s %s %s (%s) · 4K"),
                         res == 0u ? "1080p" : "4K",
                         k_depth_base[s_hr_modal.pick_depth & 1u],
                         k_fmt_base[s_hr_modal.pick_fmt & 1u],
                         k_rate_base[s_hr_modal.pick_rate & 3u],
                         pb);
            }
            zvp_ui_set_label_if_changed(s_hr_modal.lbl_hint, hint);
        }
    }
}

static const char *ui_movie_sync_tag(int32_t sync_rc)
{
    if (sync_rc == -EBUSY) {
        return ZVP_TR(" [录影中未切菜单]", " [Rec: menu locked]", " [Đang quay]");
    }
    if (sync_rc < 0) {
        return ZVP_TR(" [菜单切换未就绪]", " [Menu sync err]", " [Lỗi đồng bộ]");
    }
    return "";
}

static void hires_sync_ui(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    if (!ui || !rt || !s_hr.cat_btns[0]) {
        return;
    }
    uint8_t cur_res = 0u, cur_depth = 0u, cur_fmt = 0u, cur_rate = 2u;
    bool hires_on = hires_unpack_mode(rt->hires.mode, &cur_res, &cur_depth, &cur_fmt, &cur_rate);
    bool bin_on = hires_binning_active(rt);
    static const char *const k_d_txt[2] = { "10bit", "8bit" };
    static const char *const k_f_txt[2] = { "422", "420" };
    static const char *const k_r_txt[4] = { "50M", "100M", "150M", "200M" };

    /* Slot 0: 关闭增强 (全部恢复原厂) */
    bool is_off = (rt->hires.mode == ZVP_HIRES_MODE_OFF) && !bin_on;
    if (s_hr.cat_lbls[0]) {
        zvp_ui_set_label_if_changed(s_hr.cat_lbls[0],
                                    ZVP_TR("关闭增强 (恢复原厂 4K/1080p)", "OFF (Stock 4K/1080p)", "Tắt (4K/1080p gốc)"));
    }
    zvp_ui_set_badge_checked(s_hr.cat_badges[0], s_hr.cat_badge_lbls[0], is_off,
                             is_off ? ZVP_TR("已选", "ON", "Bật") : ZVP_TR("未选", "--", "--"));

    /* Slot 1: 4.9K 超采 1080p */
    bool is_1080 = !bin_on && hires_on && (cur_res == 0u);
    if (s_hr.cat_lbls[1]) {
        char buf[64];
        if (is_1080) {
            snprintf(buf, sizeof(buf), ZVP_TR("4.9K 1080p (%s %s %s)", "1080p (%s %s %s)", "1080p (%s %s %s)"),
                     k_d_txt[cur_depth & 1u], k_f_txt[cur_fmt & 1u], k_r_txt[cur_rate & 3u]);
            zvp_ui_set_label_if_changed(s_hr.cat_lbls[1], buf);
        } else {
            zvp_ui_set_label_if_changed(s_hr.cat_lbls[1], ZVP_TR("4.9K 超采 1080p", "4.9K -> 1080p", "4.9K -> 1080p"));
        }
    }
    zvp_ui_set_badge_checked(s_hr.cat_badges[1], s_hr.cat_badge_lbls[1], is_1080,
                             is_1080 ? ZVP_TR("已选", "ON", "Bật") : ZVP_TR("设置", "Set", "Chọn"));

    /* Slot 2: 4.9K 超采 4K */
    bool is_4k = !bin_on && hires_on && (cur_res == 1u);
    if (s_hr.cat_lbls[2]) {
        char buf[64];
        if (is_4k) {
            snprintf(buf, sizeof(buf), ZVP_TR("4.9K 4K (%s %s %s)", "4K (%s %s %s)", "4K (%s %s %s)"),
                     k_d_txt[cur_depth & 1u], k_f_txt[cur_fmt & 1u], k_r_txt[cur_rate & 3u]);
            zvp_ui_set_label_if_changed(s_hr.cat_lbls[2], buf);
        } else {
            zvp_ui_set_label_if_changed(s_hr.cat_lbls[2], ZVP_TR("4.9K 超采 4K", "4.9K -> 4K", "4.9K -> 4K"));
        }
    }
    zvp_ui_set_badge_checked(s_hr.cat_badges[2], s_hr.cat_badge_lbls[2], is_4k,
                             is_4k ? ZVP_TR("已选", "ON", "Bật") : ZVP_TR("设置", "Set", "Chọn"));

    /* Slot 3: 全幅 合并采样 1080p */
    if (s_hr.cat_lbls[3]) {
        if (bin_on) {
            const char *fps_s = (rt->opengate.mode == ZVP_OPENGATE_MODE_BINNING_24P) ? "24p" : "30p";
            uint8_t bd = (hires_on && cur_res == 2u) ? cur_depth : 1u;
            uint8_t bf = (hires_on && cur_res == 2u) ? cur_fmt : 1u;
            uint8_t br = (hires_on && cur_res == 2u) ? cur_rate : 0u;
            char buf[72];
            snprintf(buf, sizeof(buf),
                     ZVP_TR("全幅合并 1080p (%s %s %s %s)", "Bin 1080p (%s %s %s %s)", "Gộp 1080p (%s %s %s %s)"),
                     fps_s, k_d_txt[bd & 1u], k_f_txt[bf & 1u], k_r_txt[br & 3u]);
            zvp_ui_set_label_if_changed(s_hr.cat_lbls[3], buf);
        } else {
            zvp_ui_set_label_if_changed(s_hr.cat_lbls[3],
                                        ZVP_TR("全幅 合并采样 1080p", "Full-FOV Binning 1080p", "Gộp 3x3 1080p toàn khung"));
        }
    }
    zvp_ui_set_badge_checked(s_hr.cat_badges[3], s_hr.cat_badge_lbls[3], bin_on,
                             bin_on ? ZVP_TR("已选", "ON", "Bật") : ZVP_TR("设置", "Set", "Chọn"));

    if (s_hr.lbl_status) {
        char hst[224];
        const char *sync_tag = ui_movie_sync_tag(rt->movie_sync_rc);
        if (bin_on) {
            snprintf(hst, sizeof(hst), "%s | %s%s",
                     rt->opengate.status_msg[0] ? rt->opengate.status_msg : "Binning ON",
                     hires_on ? (rt->hires.status_msg[0] ? rt->hires.status_msg : "HD Boost")
                              : ZVP_TR("原厂 8bit 420 50M", "Stock 8b 420 50M", "8b 420 50M gốc"),
                     sync_tag);
        } else {
            snprintf(hst, sizeof(hst), ZVP_TR("状态: %s (切换:%u)%s", "Status: %s (cnt:%u)%s", "%s (đổi %u lần)%s"),
                     rt->hires.status_msg[0] ? rt->hires.status_msg : ZVP_TR("就绪", "Ready", "Sẵn sàng"),
                     (unsigned)rt->hires.apply_count,
                     sync_tag);
        }
        zvp_ui_set_label_if_changed(s_hr.lbl_status, hst);
    }

    hires_sync_modal_popup(ui, rt, NULL);
}

static void ui_sync_camera_movie_spec(zvp_runtime_t *rt)
{
    if (!rt) return;
    zvp_movie_spec_t want = zvp_hires_required_movie_spec((uint8_t)rt->hires.mode, (uint8_t)rt->opengate.mode);
    rt->movie_sync_rc = zvp_bridge_sync_movie_rec_preset(want);
}

static uint32_t hires_default_cat_slot(const zvp_runtime_t *rt)
{
    if (!rt) {
        return 0u;
    }
    if (hires_binning_active(rt)) {
        return 3u;
    }
    uint8_t res = 0u;
    if (!hires_unpack_mode(rt->hires.mode, &res, NULL, NULL, NULL)) {
        return 0u;
    }
    return (res == 1u) ? 2u : 1u;
}

static void trigger_hires_disable_all(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    zvp_hires_set_mode(&rt->hires, ZVP_HIRES_MODE_OFF);
    if (hires_binning_active(rt)) {
        zvp_opengate_set_mode(&rt->opengate, ZVP_OPENGATE_MODE_OFF);
    }
    ui_sync_camera_movie_spec(rt);
    zvp_runtime_save_prefs();
    zvp_logf("[hires] off(%s) -> hires=%u og=%u m_sync=%d", src ? src : "?",
             (unsigned)rt->hires.mode, (unsigned)rt->opengate.mode, (int)rt->movie_sync_rc);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_hires_select_mode(zvp_runtime_t *rt, zvp_hires_mode_t mode, const char *src)
{
    if (!rt || (uint32_t)mode >= ZVP_HIRES_MODE_COUNT) return;
    if (hires_binning_active(rt)) {
        (void)zvp_opengate_set_mode(&rt->opengate, ZVP_OPENGATE_MODE_OFF);
    }
    int rc = zvp_hires_set_mode(&rt->hires, mode);
    if (rc == 0) {
        ui_sync_camera_movie_spec(rt);
        zvp_runtime_save_prefs();
    }
    zvp_logf("[hires] select(%s) -> target=%u active=%u rc=%d m_sync=%d err=%u(%d) wr=%u msg=%s",
             src ? src : "?",
             (unsigned)mode,
             (unsigned)rt->hires.mode,
             rc,
             (int)rt->movie_sync_rc,
             (unsigned)rt->hires.last_err,
             (int)rt->hires.last_err_site,
             (unsigned)rt->hires.last_written,
             rt->hires.status_msg);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_binning_combo_apply(zvp_runtime_t *rt,
                                        uint8_t fps,
                                        zvp_hires_mode_t target_hd,
                                        const char *src)
{
    if (!rt || (uint32_t)target_hd >= ZVP_HIRES_MODE_COUNT) return;
    zvp_hires_mode_t prev_hr = rt->hires.mode;
    zvp_opengate_mode_t og_target = (fps == 0u) ? ZVP_OPENGATE_MODE_BINNING_24P : ZVP_OPENGATE_MODE_BINNING_30P;

    int hrc = zvp_hires_set_mode(&rt->hires, target_hd);
    if (hrc != 0) {
        zvp_logf("[binning] hires fail(%s) target=%u rc=%d msg=%s",
                 src ? src : "?", (unsigned)target_hd, hrc, rt->hires.status_msg);
        zvp_ui_refresh(&rt->ui);
        return;
    }
    int ogrc = zvp_opengate_set_mode(&rt->opengate, og_target);
    if (ogrc != 0) {
        (void)zvp_hires_set_mode(&rt->hires, prev_hr);
        zvp_logf("[binning] opengate fail(%s) og=%u rc=%d msg=%s",
                 src ? src : "?", (unsigned)og_target, ogrc, rt->opengate.status_msg);
        zvp_ui_refresh(&rt->ui);
        return;
    }
    ui_sync_camera_movie_spec(rt);
    zvp_runtime_save_prefs();
    zvp_logf("[binning] select(%s) -> og=%u hires=%u m_sync=%d msg=%s",
             src ? src : "?", (unsigned)rt->opengate.mode, (unsigned)rt->hires.mode,
             (int)rt->movie_sync_rc, rt->hires.status_msg);
    zvp_ui_refresh(&rt->ui);
}

static void open_hires_modal(zvp_runtime_t *rt, uint8_t target_res, const char *src)
{
    if (!rt) return;
    if (target_res > 2u) target_res = 0u;
    s_hr_modal.modal_res = target_res;

    uint8_t cur_res = 0u, cur_d = 0u, cur_f = 0u, cur_r = 2u;
    bool unpacked = hires_unpack_mode(rt->hires.mode, &cur_res, &cur_d, &cur_f, &cur_r);

    if (target_res == 2u) {
        s_hr_modal.pick_fps = (rt->opengate.mode == ZVP_OPENGATE_MODE_BINNING_24P) ? 0u : 1u;
        if (unpacked && cur_res == 2u) {
            s_hr_modal.pick_depth = cur_d;
            s_hr_modal.pick_fmt = cur_f;
            s_hr_modal.pick_rate = cur_r;
        } else if (hires_binning_active(rt) && rt->hires.mode == ZVP_HIRES_MODE_OFF) {
            s_hr_modal.pick_depth = 1u;
            s_hr_modal.pick_fmt = 1u;
            s_hr_modal.pick_rate = 0u;
        } else {
            s_hr_modal.pick_depth = 1u;
            s_hr_modal.pick_fmt = 1u;
            s_hr_modal.pick_rate = 1u;
        }
    } else if (unpacked && cur_res == target_res) {
        s_hr_modal.pick_depth = cur_d;
        s_hr_modal.pick_fmt = cur_f;
        s_hr_modal.pick_rate = cur_r;
    } else if (target_res == 0u) {
        s_hr_modal.pick_depth = 0u;
        s_hr_modal.pick_fmt = 0u;
        s_hr_modal.pick_rate = 2u;
    } else {
        s_hr_modal.pick_depth = 1u;
        s_hr_modal.pick_fmt = 1u;
        s_hr_modal.pick_rate = 2u;
    }
    s_hr_modal.open = true;
    hires_sync_modal_popup(&rt->ui, rt, NULL);

    lv_obj_t *init_btn = (target_res == 2u)
        ? s_hr_modal.fps_btns[s_hr_modal.pick_fps & 1u]
        : s_hr_modal.depth_btns[s_hr_modal.pick_depth & 1u];
    if (init_btn) {
        zvp_ui_set_focus_obj(&rt->ui, init_btn);
    }
    zvp_logf("[hires] modal open res=%u src=%s", (unsigned)target_res, src ? src : "?");
}

static void close_hires_modal(zvp_runtime_t *rt, bool restore_focus)
{
    if (!rt) return;
    uint8_t res = (s_hr_modal.modal_res <= 2u) ? s_hr_modal.modal_res : 0u;
    s_hr_modal.open = false;
    hires_sync_modal_popup(&rt->ui, rt, NULL);
    if (restore_focus) {
        uint32_t slot = (res == 0u) ? 1u : (res == 1u) ? 2u : 3u;
        if (s_hr.cat_btns[slot]) {
            zvp_ui_set_focus_obj(&rt->ui, s_hr.cat_btns[slot]);
        }
    }
}

static void hires_pick_param(zvp_runtime_t *rt, uint8_t group, uint8_t idx, const char *src)
{
    if (!rt) return;
    uint8_t res = (s_hr_modal.modal_res <= 2u) ? s_hr_modal.modal_res : 0u;
    bool sup = false;
    if (group == 3u) sup = (res == 2u && idx <= 1u);
    else if (group == 0u) sup = hires_depth_supported(res, idx);
    else if (group == 1u) sup = hires_fmt_supported(res, idx);
    else if (group == 2u) sup = hires_rate_supported(res, idx);

    if (!sup) {
        const char *msg = (res == 0u)
            ? ZVP_TR("提示: 4.9K 1080p 仅支持 422 及 100/150/200M",
                     "Notice: 4.9K 1080p supports 422 & 100-200M", "4.9K 1080p chỉ hỗ trợ 422 100-200M")
            : ZVP_TR("提示: 4.9K 4K 目前仅支持 8bit 420 150M",
                     "Notice: 4K supports 8bit 420 150M only", "4K chỉ hỗ trợ 8bit 420 150M");
        hires_sync_modal_popup(&rt->ui, rt, msg);
        return;
    }

    const char *auto_msg = NULL;
    if (group == 3u) {
        s_hr_modal.pick_fps = idx & 1u;
    } else if (group == 0u) {
        s_hr_modal.pick_depth = idx & 1u;
        if (res == 2u && s_hr_modal.pick_depth == 0u && s_hr_modal.pick_fmt == 1u) {
            s_hr_modal.pick_fmt = 0u;
            auto_msg = ZVP_TR("10bit 自动切为 422 (硬件不支持 10bit 420)",
                              "10bit auto-set 422 (10b 420 N/A)", "10bit tự chọn 422");
        }
    } else if (group == 1u) {
        s_hr_modal.pick_fmt = idx & 1u;
        if (res == 2u && s_hr_modal.pick_fmt == 1u && s_hr_modal.pick_depth == 0u) {
            s_hr_modal.pick_depth = 1u;
            auto_msg = ZVP_TR("420 自动切为 8bit (支持机内直接回放)",
                              "420 auto-set 8bit (In-cam playback OK)", "420 tự chọn 8bit");
        }
    } else if (group == 2u) {
        s_hr_modal.pick_rate = (idx <= 3u) ? idx : 1u;
    }

    zvp_hires_mode_t target = hires_resolve_mode(res, s_hr_modal.pick_depth, s_hr_modal.pick_fmt, s_hr_modal.pick_rate);
    if (target < ZVP_HIRES_MODE_COUNT) {
        if (res == 2u) {
            trigger_binning_combo_apply(rt, s_hr_modal.pick_fps, target, src);
        } else {
            trigger_hires_select_mode(rt, target, src);
        }
        if (auto_msg) {
            hires_sync_modal_popup(&rt->ui, rt, auto_msg);
        }
    } else {
        hires_sync_modal_popup(&rt->ui, rt, auto_msg);
    }
}

static void on_hires_cat_clicked(lv_event_t *e)
{
    uint32_t slot = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || slot >= 4u) return;
    zvp_ui_set_focus_obj(&rt->ui, s_hr.cat_btns[slot]);
    if (slot == 0u) {
        trigger_hires_disable_all(rt, "touch");
    } else {
        uint8_t res = (slot == 1u) ? 0u : (slot == 2u) ? 1u : 2u;
        open_hires_modal(rt, res, "touch");
    }
}

static void on_hires_modal_backdrop_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    uint32_t force = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    if (force != 0u || lv_event_get_target_obj(e) == s_hr_modal.backdrop) {
        close_hires_modal(rt, true);
    }
}

static void on_hires_modal_opt_clicked(lv_event_t *e)
{
    uint32_t code = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    uint8_t group = (uint8_t)(code >> 8u);
    uint8_t idx = (uint8_t)(code & 0xFFu);
    lv_obj_t *btn = lv_event_get_target_obj(e);
    if (btn) zvp_ui_set_focus_obj(&rt->ui, btn);
    hires_pick_param(rt, group, idx, "touch_modal");
}

static void on_hires_modal_ok_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    uint8_t res = (s_hr_modal.modal_res <= 2u) ? s_hr_modal.modal_res : 0u;
    zvp_hires_mode_t target = hires_resolve_mode(res, s_hr_modal.pick_depth, s_hr_modal.pick_fmt, s_hr_modal.pick_rate);
    if (target < ZVP_HIRES_MODE_COUNT) {
        if (res == 2u) {
            trigger_binning_combo_apply(rt, s_hr_modal.pick_fps, target, "modal_ok");
        } else if (rt->hires.mode != target || hires_binning_active(rt)) {
            trigger_hires_select_mode(rt, target, "modal_ok");
        } else {
            ui_sync_camera_movie_spec(rt);
            zvp_ui_refresh(&rt->ui);
        }
    }
    close_hires_modal(rt, true);
}

static lv_obj_t *make_hires_modal_btn(lv_obj_t *parent, int32_t w, const char *txt, uint32_t code, lv_obj_t **out_lbl)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_size(btn, w, 38);
    zvp_ui_style_mono_btn(btn);
    lv_obj_set_style_radius(btn, 6, 0);
    lv_obj_set_style_pad_hor(btn, 4, 0);
    lv_obj_add_event_cb(btn, on_hires_modal_opt_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)code);
    lv_obj_t *lbl = zvp_ui_make_label(btn, txt, &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_center(lbl);
    if (out_lbl) *out_lbl = lbl;
    return btn;
}

static void hires_build(zvp_ui_t *ui, lv_obj_t *page)
{
    (void)ui;
    memset(&s_hr, 0, sizeof(s_hr));

    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(page, 8, 0);

    static const char *const k_init_titles[3] = {
        ZVP_TR("关闭增强 (恢复原厂 4K/1080p)", "OFF (Stock 4K/1080p)", "Tắt (4K/1080p gốc)"),
        ZVP_TR("4.9K 超采 1080p", "4.9K -> 1080p", "4.9K -> 1080p"),
        ZVP_TR("4.9K 超采 4K", "4.9K -> 4K", "4.9K -> 4K")
    };

    for (uint32_t i = 0u; i < 3u; i++) {
        lv_obj_t *btn = zvp_ui_create_click_card(page, 430, 50);
        lv_obj_set_style_pad_hor(btn, 10, 0);
        lv_obj_set_style_pad_ver(btn, 4, 0);
        lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_add_event_cb(btn, on_hires_cat_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);

        lv_obj_t *lbl = zvp_ui_make_label(btn, k_init_titles[i], &zvp_font_zh20, ZVP_COLOR_WHITE);
        lv_obj_set_width(lbl, 332);
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_CLIP);
        s_hr.cat_lbls[i] = lbl;

        s_hr.cat_badges[i] = zvp_ui_make_state_badge(btn, 72, 34, ZVP_TR("未选", "--", "--"), &s_hr.cat_badge_lbls[i]);
        lv_obj_add_flag(s_hr.cat_badges[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(s_hr.cat_badges[i], on_hires_cat_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        s_hr.cat_btns[i] = btn;
    }

    /* Slot 3: 全幅 合并采样 1080p */
    lv_obj_t *bin_btn = zvp_ui_create_click_card(page, 430, 50);
    lv_obj_set_style_pad_hor(bin_btn, 10, 0);
    lv_obj_set_style_pad_ver(bin_btn, 4, 0);
    lv_obj_set_flex_flow(bin_btn, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bin_btn, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(bin_btn, on_hires_cat_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)3u);

    s_hr.cat_lbls[3] = zvp_ui_make_label(bin_btn,
                                         ZVP_TR("全幅 合并采样 1080p", "Full-FOV Binning 1080p", "Gộp 3x3 1080p toàn khung"),
                                         &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_set_width(s_hr.cat_lbls[3], 332);
    lv_label_set_long_mode(s_hr.cat_lbls[3], LV_LABEL_LONG_CLIP);

    s_hr.cat_badges[3] = zvp_ui_make_state_badge(bin_btn, 72, 34, ZVP_TR("设置", "Set", "Chọn"), &s_hr.cat_badge_lbls[3]);
    lv_obj_add_flag(s_hr.cat_badges[3], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_hr.cat_badges[3], on_hires_cat_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)3u);
    s_hr.cat_btns[3] = bin_btn;

    /* 底部录制与机内回放指引卡片 */
    lv_obj_t *info_card = zvp_ui_create_card(page, 430, 134);
    lv_obj_set_style_pad_ver(info_card, 8, 0);
    lv_obj_set_flex_flow(info_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(info_card, 5, 0);

    zvp_ui_make_label(info_card,
                      ZVP_TR("4.9K 超采设 4K 30p · 全幅合并设 HD 24p/30p",
                             "4.9K->Cam 4K 30p · Binning->Cam HD 24p/30p", "4.9K->4K 30p · Gộp->HD 24p/30p"),
                      &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_t *lbl_hint = zvp_ui_make_label(
        info_card,
        ZVP_TR("8bit 420 支持机内回放 · 422 需导出电脑观看 (仅 RAM)",
               "8b 420 in-cam playback OK · 422 PC only (RAM-only)", "8b 420 phát máy OK · 422 xem PC"),
        &zvp_font_zh18,
        ZVP_COLOR_TEXT_SUB);
    lv_label_set_long_mode(lbl_hint, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lbl_hint, 400);

    s_hr.lbl_status = zvp_ui_make_label(info_card, ZVP_TR("状态: 就绪", "Status: Ready", "Sẵn sàng"), &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_label_set_long_mode(s_hr.lbl_status, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(s_hr.lbl_status, 400);
}

static void hires_build_layers(zvp_ui_t *ui, lv_obj_t *scr)
{
    (void)ui;
    memset(&s_hr_modal, 0, sizeof(s_hr_modal));

    s_hr_modal.backdrop = lv_obj_create(scr);
    lv_obj_remove_style_all(s_hr_modal.backdrop);
    lv_obj_set_pos(s_hr_modal.backdrop, 0, 0);
    lv_obj_set_size(s_hr_modal.backdrop, ZVP_SCREEN_WIDTH, ZVP_SCREEN_HEIGHT);
    lv_obj_set_style_bg_color(s_hr_modal.backdrop, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(s_hr_modal.backdrop, 128, 0);
    lv_obj_add_flag(s_hr_modal.backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(s_hr_modal.backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(s_hr_modal.backdrop, on_hires_modal_backdrop_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)0u);

    s_hr_modal.win = lv_obj_create(s_hr_modal.backdrop);
    lv_obj_set_pos(s_hr_modal.win, 114, 14);
    lv_obj_set_size(s_hr_modal.win, 508, 452);
    zvp_ui_style_glass_panel(s_hr_modal.win, 10);
    lv_obj_set_style_bg_opa(s_hr_modal.win, 238, 0);
    lv_obj_set_style_border_width(s_hr_modal.win, 2, 0);
    lv_obj_set_style_border_opa(s_hr_modal.win, 220, 0);
    lv_obj_set_style_pad_all(s_hr_modal.win, 10, 0);
    lv_obj_set_flex_flow(s_hr_modal.win, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_hr_modal.win, 5, 0);
    lv_obj_clear_flag(s_hr_modal.win, LV_OBJ_FLAG_SCROLLABLE);

    /* 顶栏 */
    lv_obj_t *hdr = lv_obj_create(s_hr_modal.win);
    lv_obj_remove_style_all(hdr);
    lv_obj_set_size(hdr, 484, 32);
    lv_obj_set_flex_flow(hdr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(hdr, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(hdr, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    s_hr_modal.lbl_title = zvp_ui_make_label(hdr, ZVP_TR("4.9K 超采 1080p", "4.9K -> 1080p", "4.9K -> 1080p"), &zvp_font_zh24, ZVP_COLOR_WHITE);

    s_hr_modal.btn_close = lv_button_create(hdr);
    lv_obj_set_size(s_hr_modal.btn_close, 72, 28);
    zvp_ui_style_mono_btn(s_hr_modal.btn_close);
    lv_obj_add_event_cb(s_hr_modal.btn_close, on_hires_modal_backdrop_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)1u);
    lv_obj_t *lbl_cls = zvp_ui_make_label(s_hr_modal.btn_close, ZVP_TR("关闭", "Close", "Đóng"), &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_center(lbl_cls);

    /* 分组0: 帧率 (24p / 25·30p, 仅全幅合并采样显示) */
    s_hr_modal.lbl_fps_title = zvp_ui_make_label(s_hr_modal.win, ZVP_TR("帧率时序", "Framerate", "Khung hình"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    s_hr_modal.fps_row = lv_obj_create(s_hr_modal.win);
    lv_obj_remove_style_all(s_hr_modal.fps_row);
    lv_obj_set_size(s_hr_modal.fps_row, 484, 40);
    lv_obj_set_flex_flow(s_hr_modal.fps_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(s_hr_modal.fps_row, 8, 0);
    lv_obj_clear_flag(s_hr_modal.fps_row, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    s_hr_modal.fps_btns[0] = make_hires_modal_btn(s_hr_modal.fps_row, 238, "24p",    (3u << 8u) | 0u, &s_hr_modal.fps_lbls[0]);
    s_hr_modal.fps_btns[1] = make_hires_modal_btn(s_hr_modal.fps_row, 238, "25/30p", (3u << 8u) | 1u, &s_hr_modal.fps_lbls[1]);

    /* 分组1: 色深 (10bit / 8bit) */
    zvp_ui_make_label(s_hr_modal.win, ZVP_TR("色深选择", "Bit Depth", "Độ sâu màu"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_t *row_d = lv_obj_create(s_hr_modal.win);
    lv_obj_remove_style_all(row_d);
    lv_obj_set_size(row_d, 484, 40);
    lv_obj_set_flex_flow(row_d, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row_d, 8, 0);
    lv_obj_clear_flag(row_d, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    s_hr_modal.depth_btns[0] = make_hires_modal_btn(row_d, 238, "10bit", (0u << 8u) | 0u, &s_hr_modal.depth_lbls[0]);
    s_hr_modal.depth_btns[1] = make_hires_modal_btn(row_d, 238, "8bit",  (0u << 8u) | 1u, &s_hr_modal.depth_lbls[1]);

    /* 分组2: 录制采样 (422 / 420) */
    zvp_ui_make_label(s_hr_modal.win, ZVP_TR("录制采样", "Chroma", "Lấy mẫu màu"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_t *row_f = lv_obj_create(s_hr_modal.win);
    lv_obj_remove_style_all(row_f);
    lv_obj_set_size(row_f, 484, 40);
    lv_obj_set_flex_flow(row_f, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row_f, 8, 0);
    lv_obj_clear_flag(row_f, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    s_hr_modal.fmt_btns[0] = make_hires_modal_btn(row_f, 238, "422", (1u << 8u) | 0u, &s_hr_modal.fmt_lbls[0]);
    s_hr_modal.fmt_btns[1] = make_hires_modal_btn(row_f, 238, "420", (1u << 8u) | 1u, &s_hr_modal.fmt_lbls[1]);

    /* 分组3: 码率 (50M / 100M / 150M / 200M) */
    zvp_ui_make_label(s_hr_modal.win, ZVP_TR("码率", "Bitrate", "Bitrate"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_t *row_r = lv_obj_create(s_hr_modal.win);
    lv_obj_remove_style_all(row_r);
    lv_obj_set_size(row_r, 484, 40);
    lv_obj_set_flex_flow(row_r, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row_r, 8, 0);
    lv_obj_clear_flag(row_r, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    s_hr_modal.rate_btns[0] = make_hires_modal_btn(row_r, 115, "50M",  (2u << 8u) | 0u, &s_hr_modal.rate_lbls[0]);
    s_hr_modal.rate_btns[1] = make_hires_modal_btn(row_r, 115, "100M", (2u << 8u) | 1u, &s_hr_modal.rate_lbls[1]);
    s_hr_modal.rate_btns[2] = make_hires_modal_btn(row_r, 115, "150M", (2u << 8u) | 2u, &s_hr_modal.rate_lbls[2]);
    s_hr_modal.rate_btns[3] = make_hires_modal_btn(row_r, 115, "200M", (2u << 8u) | 3u, &s_hr_modal.rate_lbls[3]);

    /* 底部状态提示 + 确定/启用按钮 */
    lv_obj_t *ftr = lv_obj_create(s_hr_modal.win);
    lv_obj_remove_style_all(ftr);
    lv_obj_set_size(ftr, 484, 54);
    lv_obj_set_flex_flow(ftr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ftr, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_top(ftr, 4, 0);
    lv_obj_clear_flag(ftr, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    s_hr_modal.lbl_hint = zvp_ui_make_label(ftr, "", &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_label_set_long_mode(s_hr_modal.lbl_hint, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(s_hr_modal.lbl_hint, 358);

    s_hr_modal.btn_ok = lv_button_create(ftr);
    lv_obj_set_size(s_hr_modal.btn_ok, 114, 40);
    zvp_ui_style_mono_btn(s_hr_modal.btn_ok);
    lv_obj_set_style_radius(s_hr_modal.btn_ok, 6, 0);
    lv_obj_add_event_cb(s_hr_modal.btn_ok, on_hires_modal_ok_clicked, LV_EVENT_CLICKED, NULL);
    s_hr_modal.lbl_ok = zvp_ui_make_label(s_hr_modal.btn_ok, ZVP_TR("确定", "OK", "Xong"), &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_center(s_hr_modal.lbl_ok);

    lv_obj_add_flag(s_hr_modal.backdrop, LV_OBJ_FLAG_HIDDEN);
}

static lv_obj_t *hires_initial_focus(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    hires_sync_ui(ui, rt);
    uint32_t sel = hires_default_cat_slot(rt);
    return s_hr.cat_btns[sel];
}

static void hires_on_enter(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    if (rt) {
        hires_sync_ui(ui, rt);
    }
}

static bool hires_handle_modal_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    if (!s_hr_modal.open) {
        return false;
    }
    lv_obj_t *cur = ui->focused_obj;
    bool show_fps = (s_hr_modal.modal_res == 2u);
    /* 0..1=帧率(24p,25/30p), 2..3=色深(10b,8b), 4..5=采样(422,420), 6..9=码率(50M..200M), 10=确定, 11=关闭 */
    lv_obj_t *m_objs[12] = {
        s_hr_modal.fps_btns[0],   s_hr_modal.fps_btns[1],
        s_hr_modal.depth_btns[0], s_hr_modal.depth_btns[1],
        s_hr_modal.fmt_btns[0],   s_hr_modal.fmt_btns[1],
        s_hr_modal.rate_btns[0],  s_hr_modal.rate_btns[1], s_hr_modal.rate_btns[2], s_hr_modal.rate_btns[3],
        s_hr_modal.btn_ok,
        s_hr_modal.btn_close
    };
    int first_m = show_fps ? 0 : 2;
    int span_m = 12 - first_m;
    int cur_m = -1;
    for (int k = first_m; k < 12; k++) {
        if (cur == m_objs[k]) {
            cur_m = k;
            break;
        }
    }
    if (cur_m < 0) {
        int def_m = show_fps ? (int)(s_hr_modal.pick_fps & 1u) : (2 + (int)(s_hr_modal.pick_depth & 1u));
        zvp_ui_set_focus_obj(ui, m_objs[def_m]);
        return true;
    }
    if (act_mask & ZVP_ACT_DIAL_PREV) {
        int rel = (cur_m - first_m + span_m - 1) % span_m;
        zvp_ui_set_focus_obj(ui, m_objs[first_m + rel]);
    } else if (act_mask & ZVP_ACT_DIAL_NEXT) {
        int rel = (cur_m - first_m + 1) % span_m;
        zvp_ui_set_focus_obj(ui, m_objs[first_m + rel]);
    } else if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_NAV_RIGHT)) {
        bool is_r = (act_mask & ZVP_ACT_NAV_RIGHT) != 0u;
        int next_m = cur_m;
        if (cur_m <= 1) next_m = cur_m ^ 1;
        else if (cur_m <= 3) next_m = 2 + ((cur_m - 2) ^ 1);
        else if (cur_m <= 5) next_m = 4 + ((cur_m - 4) ^ 1);
        else if (cur_m <= 9) next_m = 6 + ((cur_m - 6 + (is_r ? 1 : 3)) % 4);
        else if (!is_r) {
            close_hires_modal(rt, true);
            return true;
        }
        zvp_ui_set_focus_obj(ui, m_objs[next_m]);
    } else if (act_mask & ZVP_ACT_NAV_UP) {
        int up_map[12] = { 11, 11, 0, 1, 2, 3, 4, 4, 5, 5, 8, 10 };
        int nm = up_map[cur_m];
        if (!show_fps && nm < 2) nm = 11;
        zvp_ui_set_focus_obj(ui, m_objs[nm]);
    } else if (act_mask & ZVP_ACT_NAV_DOWN) {
        int dn_map[12] = { 2, 3, 4, 5, 6, 8, 10, 10, 10, 10, 11, 0 };
        int nm = dn_map[cur_m];
        if (!show_fps && cur_m == 11) nm = 2;
        zvp_ui_set_focus_obj(ui, m_objs[nm]);
    } else if (act_mask & ZVP_ACT_NAV_ENTER) {
        if (cur_m <= 1) hires_pick_param(rt, 3u, (uint8_t)cur_m, "key_modal");
        else if (cur_m <= 3) hires_pick_param(rt, 0u, (uint8_t)(cur_m - 2), "key_modal");
        else if (cur_m <= 5) hires_pick_param(rt, 1u, (uint8_t)(cur_m - 4), "key_modal");
        else if (cur_m <= 9) hires_pick_param(rt, 2u, (uint8_t)(cur_m - 6), "key_modal");
        else if (cur_m == 10) on_hires_modal_ok_clicked(NULL);
        else close_hires_modal(rt, true);
    }
    return true;
}

static bool hires_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    lv_obj_t *cur = ui->focused_obj;
    int cur_idx = -1;
    for (int i = 0; i < 4; i++) {
        if (cur == s_hr.cat_btns[i]) {
            cur_idx = i;
            break;
        }
    }
    if (cur_idx < 0) {
        uint32_t sel = hires_default_cat_slot(rt);
        zvp_ui_set_focus_obj(ui, s_hr.cat_btns[sel]);
        return true;
    }
    if (act_mask & ZVP_ACT_NAV_LEFT) {
        zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_1080P_OVERSAMPLE]);
    } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
        zvp_ui_set_focus_obj(ui, s_hr.cat_btns[(cur_idx + 3) % 4]);
    } else if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
        zvp_ui_set_focus_obj(ui, s_hr.cat_btns[(cur_idx + 1) % 4]);
    } else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_NAV_ENTER)) {
        if (cur_idx == 0) {
            if (act_mask & ZVP_ACT_NAV_ENTER) {
                trigger_hires_disable_all(rt, "key");
            }
        } else {
            uint8_t res = (cur_idx == 1) ? 0u : (cur_idx == 2) ? 1u : 2u;
            open_hires_modal(rt, res, "key");
        }
    }
    return true;
}

static void hires_refresh(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    hires_sync_ui(ui, rt);
}

static void hires_sync_overlay(zvp_ui_t *ui, const zvp_runtime_t *rt, bool menu_visible, bool active)
{
    (void)ui;
    (void)rt;
    if (!menu_visible || !active) {
        s_hr_modal.open = false;
        if (s_hr_modal.backdrop) {
            lv_obj_add_flag(s_hr_modal.backdrop, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void hires_reset_state(zvp_ui_t *ui)
{
    (void)ui;
    s_hr_modal.open = false;
}

const zvp_ui_page_ops_t g_zvp_ui_page_hires = {
    .build             = hires_build,
    .build_layers      = hires_build_layers,
    .get_initial_focus = hires_initial_focus,
    .on_enter          = hires_on_enter,
    .handle_modal_key  = hires_handle_modal_key,
    .on_key            = hires_on_key,
    .refresh           = hires_refresh,
    .sync_overlay      = hires_sync_overlay,
    .reset_state       = hires_reset_state
};
