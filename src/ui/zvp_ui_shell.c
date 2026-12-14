#include "zvp_ui_internal.h"
#include <string.h>

static const zvp_ui_page_ops_t *const k_page_ops[ZVP_PAGE_COUNT] = {
    [ZVP_PAGE_CUSTOM_SHUTTER]  = &g_zvp_ui_page_sound,
    [ZVP_PAGE_ASPECT_RATIO]    = &g_zvp_ui_page_aspect,
    [ZVP_PAGE_1080P_OVERSAMPLE]= &g_zvp_ui_page_hires,
    [ZVP_PAGE_COLOR_CAL]       = &g_zvp_ui_page_color_cal,
    [ZVP_PAGE_ZOOM_LEVER]      = &g_zvp_ui_page_zoom_lever,
#if ZVP_FEAT_CRAW
    [ZVP_PAGE_2K_CRAW]         = &g_zvp_ui_page_craw,
    [ZVP_PAGE_USB_REC]         = NULL,
#endif
#if ZVP_FEAT_SAFETY_SHUTTER
    [ZVP_PAGE_SAFETY_SHUTTER]  = &g_zvp_ui_page_safety,
#endif
#if ZVP_FEAT_FOCUS_BRACKET
    [ZVP_PAGE_FOCUS_BRACKET]   = &g_zvp_ui_page_focus_bracket,
#endif
    [ZVP_PAGE_SETTINGS]        = &g_zvp_ui_page_settings
};

static const zvp_ui_page_ops_t *page_ops_at(zvp_ui_page_t page)
{
    if ((uint32_t)page >= ZVP_PAGE_COUNT) {
        return NULL;
    }
    return k_page_ops[page];
}

static void on_nav_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    uintptr_t idx = (uintptr_t)lv_event_get_user_data(e);
    zvp_logf("click nav -> page=%u (tp=(%d,%d))",
             (unsigned)idx, (int)rt->diag_last_tp_x, (int)rt->diag_last_tp_y);
    zvp_ui_switch_page(&rt->ui, (zvp_ui_page_t)idx);
    zvp_ui_set_focus_obj(&rt->ui, lv_event_get_target_obj(e));
}

void zvp_ui_build(zvp_ui_t *ui)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!ui || ui->built || !rt) {
        return;
    }

    ui->input_group = lv_group_create();

    /* 全画幅透明根容器：背景完全透传实时取景与原生参数 */
    ui->scr = lv_screen_active();
    lv_obj_set_style_bg_opa(ui->scr, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(ui->scr, 0, 0);
    lv_obj_set_scrollbar_mode(ui->scr, LV_SCROLLBAR_MODE_OFF);
    lv_obj_clear_flag(ui->scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(ui->scr, LV_OBJ_FLAG_CLICKABLE);

    /* 最底层：纵横比实时取景遮罩与构图线画布 (640x480 全屏，无任何交互) */
    zvp_ui_overlay_aspect_build(ui, ui->scr);

    /* 回放对焦框：位于菜单之下、取景之上 */
    zvp_ui_overlay_pb_focus_build(ui, ui->scr);

    /* 左侧一级菜单栏：保持 96x464 紧凑外框，选项扩大至 85x48 防触控误触 */
    ui->left_nav = lv_obj_create(ui->scr);
    lv_obj_set_pos(ui->left_nav, 8, 8);
    lv_obj_set_size(ui->left_nav, 96, 464);
    zvp_ui_style_glass_panel(ui->left_nav, 10);
    lv_obj_set_style_pad_hor(ui->left_nav, 3, 0);
    lv_obj_set_style_pad_ver(ui->left_nav, 4, 0);
    lv_obj_set_flex_flow(ui->left_nav, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(ui->left_nav, 3, 0);
    lv_obj_set_scrollbar_mode(ui->left_nav, LV_SCROLLBAR_MODE_OFF);
    lv_obj_clear_flag(ui->left_nav, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(ui->left_nav, LV_OBJ_FLAG_CLICKABLE);

    /* 可垂直滚动的一级菜单列表容器 */
    ui->nav_list = lv_obj_create(ui->left_nav);
    lv_obj_remove_style_all(ui->nav_list);
    lv_obj_set_size(ui->nav_list, 88, 428);
    lv_obj_set_flex_flow(ui->nav_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(ui->nav_list, 5, 0);
    lv_obj_set_style_bg_opa(ui->nav_list, LV_OPA_TRANSP, 0);
    lv_obj_add_flag(ui->nav_list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(ui->nav_list, LV_DIR_VER);
    lv_obj_clear_flag(ui->nav_list, LV_OBJ_FLAG_SCROLL_ELASTIC);
    lv_obj_set_scrollbar_mode(ui->nav_list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_width(ui->nav_list, 3, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_right(ui->nav_list, 0, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(ui->nav_list, lv_color_hex(0xFFFFFF), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(ui->nav_list, LV_OPA_60, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(ui->nav_list, 2, LV_PART_SCROLLBAR);

    static const char *nav_titles[ZVP_PAGE_COUNT] = {
        ZVP_TR("快门音", "Sound", "Âm"),
        ZVP_TR("比例", "Ratio", "Tỷ lệ"),
        ZVP_TR("采样", "Sample", "Lấy mẫu"),
        ZVP_TR("校色", "Color", "Màu"),
        ZVP_TR("拨杆", "Lever", "Cần zoom"),
#if ZVP_FEAT_CRAW
        "cRAW",
        ZVP_TR("外录", "Rec", "Ghi"),
#endif
#if ZVP_FEAT_SAFETY_SHUTTER
        ZVP_TR("快门限", "Safety", "An toàn"),
#endif
#if ZVP_FEAT_FOCUS_BRACKET
        ZVP_TR("对焦包", "FocusBrk", "Bù nét"),
#endif
        ZVP_TR("设置", "Setup", "Cài đặt")
    };
    for (int i = 0; i < ZVP_PAGE_COUNT; ++i) {
        lv_obj_t *btn = lv_button_create(ui->nav_list);
        lv_obj_set_size(btn, 85, 48);
        zvp_ui_style_mono_btn(btn);
        lv_obj_set_style_pad_hor(btn, 2, 0);
        lv_obj_set_style_pad_ver(btn, 4, 0);
        lv_obj_add_event_cb(btn, on_nav_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        lv_obj_t *lbl = zvp_ui_make_label(btn, nav_titles[i], &zvp_font_zh20, ZVP_COLOR_WHITE);
        lv_obj_center(lbl);
        ui->nav_btns[i] = btn;
    }

    ui->lbl_nav_hint = zvp_ui_make_label(ui->left_nav, ZVP_TR("C1 开/关", "C1 Menu", "Menu C1"), &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_set_width(ui->lbl_nav_hint, 88);
    lv_obj_set_style_text_align(ui->lbl_nav_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_top(ui->lbl_nav_hint, 1, 0);

    /* 右侧二级操作区：非LUT页为 522x464，LUT页极限压窄至 108x418 留出右半屏透明取景 */
    ui->right_panel = lv_obj_create(ui->scr);
    lv_obj_set_pos(ui->right_panel, 110, 8);
    lv_obj_set_size(ui->right_panel, 522, 464);
    zvp_ui_style_glass_panel(ui->right_panel, 10);
    lv_obj_set_style_pad_all(ui->right_panel, 10, 0);
    lv_obj_set_scrollbar_mode(ui->right_panel, LV_SCROLLBAR_MODE_OFF);
    lv_obj_clear_flag(ui->right_panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(ui->right_panel, LV_OBJ_FLAG_CLICKABLE);

    for (int i = 0; i < ZVP_PAGE_COUNT; ++i) {
        lv_obj_t *p = lv_obj_create(ui->right_panel);
        lv_obj_remove_style_all(p);
        lv_obj_set_pos(p, 0, 0);
        if (i == ZVP_PAGE_COLOR_CAL) {
            lv_obj_set_size(p, 124, 452);
        } else {
            lv_obj_set_size(p, 502, 444);
            lv_obj_set_style_pad_left(p, 36, 0);
        }
        lv_obj_clear_flag(p, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
        ui->pages[i] = p;
    }

    for (int i = 0; i < ZVP_PAGE_COUNT; ++i) {
        const zvp_ui_page_ops_t *ops = k_page_ops[i];
        if (ops && ops->build && ui->pages[i]) {
            ops->build(ui, ui->pages[i]);
        }
    }

    zvp_ui_overlay_mini_build(ui, ui->scr);
#if ZVP_FEAT_SAFETY_SHUTTER
    zvp_ui_safety_toast_build(ui, ui->scr);
#endif
    zvp_ui_overlay_palette_build(ui, ui->scr);
    zvp_ui_overlay_lut_drawer_build(ui, ui->scr);

    for (int i = 0; i < ZVP_PAGE_COUNT; ++i) {
        const zvp_ui_page_ops_t *ops = k_page_ops[i];
        if (ops && ops->build_layers) {
            ops->build_layers(ui, ui->scr);
        }
    }

    ui->built = true;
    zvp_ui_switch_page(ui, ZVP_PAGE_CUSTOM_SHUTTER);
    zvp_ui_set_focus_obj(ui, ui->nav_btns[ZVP_PAGE_CUSTOM_SHUTTER]);
    zvp_ui_refresh(ui);
}

void zvp_ui_switch_page(zvp_ui_t *ui, zvp_ui_page_t page)
{
    if (!ui || !ui->built || page >= ZVP_PAGE_COUNT) {
        return;
    }
    zvp_runtime_t *rt = zvp_runtime_get();
    ui->active_page = page;

    if (ui->right_panel) {
        if (page == ZVP_PAGE_COLOR_CAL) {
            lv_obj_set_pos(ui->right_panel, 110, 8);
            lv_obj_set_size(ui->right_panel, 136, 464);
            lv_obj_set_style_pad_all(ui->right_panel, 6, 0);
        } else {
            lv_obj_set_pos(ui->right_panel, 110, 8);
            lv_obj_set_size(ui->right_panel, 522, 464);
            lv_obj_set_style_pad_all(ui->right_panel, 10, 0);
        }
    }

    for (int i = 0; i < ZVP_PAGE_COUNT; ++i) {
        if (i == (int)page) {
            lv_obj_add_state(ui->nav_btns[i], LV_STATE_CHECKED);
            lv_obj_t *lbl = lv_obj_get_child(ui->nav_btns[i], 0);
            if (lbl) lv_obj_set_style_text_color(lbl, ZVP_COLOR_BG_BLACK, 0);
            lv_obj_clear_flag(ui->pages[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_clear_state(ui->nav_btns[i], LV_STATE_CHECKED);
            lv_obj_t *lbl = lv_obj_get_child(ui->nav_btns[i], 0);
            if (lbl) lv_obj_set_style_text_color(lbl, ZVP_COLOR_WHITE, 0);
            lv_obj_add_flag(ui->pages[i], LV_OBJ_FLAG_HIDDEN);
        }
    }

    const zvp_ui_page_ops_t *ops = page_ops_at(page);
    if (ops && ops->on_enter) {
        ops->on_enter(ui, rt);
    }

    zvp_ui_sync_overlay(ui);
}

bool zvp_ui_handle_nav_key(zvp_ui_t *ui, uint32_t act_mask)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!ui || !ui->built || !rt) {
        return false;
    }

    if (rt->input.lut_drawer_open && !rt->input.menu_visible) {
        return zvp_ui_overlay_lut_drawer_on_key(ui, rt, act_mask);
    }

    const zvp_ui_page_ops_t *active_ops = page_ops_at(ui->active_page);

    /* 0. 优先由当前页面的模态/浮层（如 LUT 微调条、拨杆下拉框、采样二级弹窗）拦截按键 */
    if (active_ops && active_ops->handle_modal_key &&
        active_ops->handle_modal_key(ui, rt, act_mask)) {
        return true;
    }

    lv_obj_t *cur = ui->focused_obj;
    if (!cur) {
        cur = ui->nav_btns[ui->active_page];
        zvp_ui_set_focus_obj(ui, cur);
    }

    /* 1. 焦点位于左侧一级菜单栏 */
    for (int i = 0; i < ZVP_PAGE_COUNT; ++i) {
        if (cur == ui->nav_btns[i]) {
            if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
                int next = (i + ZVP_PAGE_COUNT - 1) % ZVP_PAGE_COUNT;
                zvp_ui_switch_page(ui, (zvp_ui_page_t)next);
                zvp_ui_set_focus_obj(ui, ui->nav_btns[next]);
                return true;
            }
            if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
                int next = (i + 1) % ZVP_PAGE_COUNT;
                zvp_ui_switch_page(ui, (zvp_ui_page_t)next);
                zvp_ui_set_focus_obj(ui, ui->nav_btns[next]);
                return true;
            }
            if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_NAV_ENTER)) {
                zvp_ui_switch_page(ui, (zvp_ui_page_t)i);
                const zvp_ui_page_ops_t *dst_ops = page_ops_at((zvp_ui_page_t)i);
                if (dst_ops && dst_ops->get_initial_focus) {
                    lv_obj_t *first = dst_ops->get_initial_focus(ui, rt);
                    if (first) {
                        zvp_ui_set_focus_obj(ui, first);
                    }
                }
                return true;
            }
            return true;
        }
    }

    /* 2. 分发到当前激活二级页面处理 */
    if (active_ops && active_ops->on_key) {
        return active_ops->on_key(ui, rt, act_mask);
    }
    return false;
}

void zvp_ui_refresh(zvp_ui_t *ui)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!ui || !ui->built || !rt) {
        return;
    }

    for (int i = 0; i < ZVP_PAGE_COUNT; ++i) {
        const zvp_ui_page_ops_t *ops = k_page_ops[i];
        if (ops && ops->refresh) {
            ops->refresh(ui, rt);
        }
    }

    zvp_ui_overlay_mini_refresh(ui, rt);
    zvp_ui_overlay_palette_refresh(ui, rt);
    if (rt->input.lut_drawer_open) {
        zvp_ui_overlay_lut_drawer_refresh(ui, rt);
    }
}

void zvp_ui_sync_overlay(zvp_ui_t *ui)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!ui || !rt) {
        return;
    }

    bool show_menu = rt->input.menu_visible && !rt->input.lut_drawer_open;
    bool show_drawer = rt->input.lut_drawer_open && !rt->input.menu_visible;
    rt->input.palette_active = rt->palette.enabled;
    bool show_mini = (!show_menu && !show_drawer) && rt->mini_widget_enabled;
    bool show_pal = (!show_menu && !show_drawer) && rt->palette.enabled;
    bool show_pal_picker = zvp_ui_overlay_palette_picker_open(show_pal);
    bool show_aspect = zvp_aspect_should_display(&rt->aspect, show_menu || show_drawer);
#if ZVP_FEAT_SAFETY_SHUTTER
    bool show_safety_toast = (!show_menu && !show_drawer) && (rt->safety_toast_until_ms != 0u);
#else
    bool show_safety_toast = false;
#endif
    int pbf_x = 0, pbf_y = 0, pbf_w = 0, pbf_h = 0;
    bool show_pb_focus = (!show_menu && !show_drawer) &&
                         zvp_pb_focus_screen_rect(&pbf_x, &pbf_y, &pbf_w, &pbf_h);
    bool need_overlay = show_menu || show_drawer || show_mini || show_pal || show_aspect ||
                        show_safety_toast || show_pb_focus;

    static bool s_was_overlay = false;

    if (need_overlay) {
        if (zvp_bridge_ensure_canvas(&rt->bridge) == 0) {
            if (!rt->lvgl.initialized) {
                (void)zvp_lvgl_port_init(&rt->lvgl, &rt->bridge);
            }
            if (rt->lvgl.initialized && !ui->built) {
                if (show_menu || show_drawer || show_mini || show_pal ||
                    show_aspect || show_safety_toast) {
                    zvp_ui_build(ui);
                } else {
                    /* 仅回放对焦框：不构建整页 UI，避免回放时触发音量扫描等副作用 */
                    zvp_ui_overlay_pb_focus_build(ui, lv_screen_active());
                }
            }
        }
        if (ui->built) {
            if (show_menu) {
                lv_obj_clear_flag(ui->left_nav, LV_OBJ_FLAG_HIDDEN);
                lv_obj_clear_flag(ui->right_panel, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(ui->left_nav, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(ui->right_panel, LV_OBJ_FLAG_HIDDEN);
            }
            for (int i = 0; i < ZVP_PAGE_COUNT; ++i) {
                const zvp_ui_page_ops_t *ops = k_page_ops[i];
                if (ops && ops->sync_overlay) {
                    ops->sync_overlay(ui, rt, show_menu, ui->active_page == (zvp_ui_page_t)i);
                }
            }
            zvp_ui_overlay_mini_sync(ui, show_mini);
            zvp_ui_overlay_palette_sync(ui, show_pal, show_pal_picker);
            zvp_ui_overlay_aspect_sync(ui, rt, show_aspect);
            zvp_ui_overlay_pb_focus_sync(ui, show_pb_focus, pbf_x, pbf_y, pbf_w, pbf_h);
            zvp_ui_overlay_lut_drawer_sync(ui, rt, show_drawer);
#if ZVP_FEAT_SAFETY_SHUTTER
            zvp_ui_show_safety_toast(ui, rt);
#endif
            zvp_ui_refresh(ui);
#if ZVP_FEAT_SAFETY_SHUTTER
            if (!s_was_overlay && ui->active_page == ZVP_PAGE_SAFETY_SHUTTER &&
                ui->pages[ZVP_PAGE_SAFETY_SHUTTER]) {
                lv_obj_update_layout(ui->pages[ZVP_PAGE_SAFETY_SHUTTER]);
                lv_obj_scroll_to_y(ui->pages[ZVP_PAGE_SAFETY_SHUTTER], 60, LV_ANIM_OFF);
            }
#endif
            if (!s_was_overlay && ui->scr) {
                lv_obj_invalidate(ui->scr);
            }
        } else {
            /* 未构建整页 UI 时只同步回放对焦框 */
            zvp_ui_overlay_pb_focus_sync(ui, show_pb_focus, pbf_x, pbf_y, pbf_w, pbf_h);
        }
        zvp_input_set_mini_widget(&rt->input,
                                  show_mini,
                                  ZVP_MINI_WIDGET_X,
                                  ZVP_MINI_WIDGET_Y,
                                  ZVP_MINI_WIDGET_W,
                                  ZVP_MINI_WIDGET_H);
        zvp_input_set_extra_float(&rt->input, 0u, show_pal,
                                  ZVP_PAL_WIN_X, ZVP_PAL_WIN_Y, ZVP_PAL_WIN_W, ZVP_PAL_WIN_H);
        zvp_input_set_extra_float(&rt->input, 1u, show_pal_picker,
                                  ZVP_PAL_PICKER_X, ZVP_PAL_PICKER_Y, ZVP_PAL_PICKER_W, ZVP_PAL_PICKER_H);
        zvp_bridge_set_overlay_visible(&rt->bridge, true);
        s_was_overlay = true;
    } else {
        zvp_input_set_mini_widget(&rt->input,
                                  false,
                                  ZVP_MINI_WIDGET_X,
                                  ZVP_MINI_WIDGET_Y,
                                  ZVP_MINI_WIDGET_W,
                                  ZVP_MINI_WIDGET_H);
        zvp_input_set_extra_float(&rt->input, 0u, false,
                                  ZVP_PAL_WIN_X, ZVP_PAL_WIN_Y, ZVP_PAL_WIN_W, ZVP_PAL_WIN_H);
        zvp_input_set_extra_float(&rt->input, 1u, false,
                                  ZVP_PAL_PICKER_X, ZVP_PAL_PICKER_Y, ZVP_PAL_PICKER_W, ZVP_PAL_PICKER_H);
        if (ui->built) {
            lv_obj_add_flag(ui->left_nav, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(ui->right_panel, LV_OBJ_FLAG_HIDDEN);
            for (int i = 0; i < ZVP_PAGE_COUNT; ++i) {
                const zvp_ui_page_ops_t *ops = k_page_ops[i];
                if (ops && ops->sync_overlay) {
                    ops->sync_overlay(ui, rt, false, false);
                }
            }
            zvp_ui_overlay_mini_sync(ui, false);
            zvp_ui_overlay_palette_sync(ui, false, false);
            zvp_ui_overlay_lut_drawer_sync(ui, rt, false);
            zvp_ui_overlay_pb_focus_sync(ui, false, 0, 0, 0, 0);
#if ZVP_FEAT_SAFETY_SHUTTER
            zvp_ui_safety_toast_hide(ui);
#endif
            zvp_ui_overlay_aspect_sync(ui, rt, false);
        } else {
            zvp_ui_overlay_pb_focus_sync(ui, false, 0, 0, 0, 0);
        }
        if (s_was_overlay) {
            zvp_bridge_clear_canvas(&rt->bridge);
            s_was_overlay = false;
        }
        zvp_bridge_set_overlay_visible(&rt->bridge, false);
    }
}

void zvp_ui_set_visible(zvp_ui_t *ui, bool visible)
{
    (void)visible;
    zvp_ui_sync_overlay(ui);
}

void zvp_ui_reset_state(zvp_ui_t *ui)
{
    for (int i = 0; i < ZVP_PAGE_COUNT; ++i) {
        const zvp_ui_page_ops_t *ops = k_page_ops[i];
        if (ops && ops->reset_state) {
            ops->reset_state(ui);
        }
    }
    zvp_ui_overlay_palette_reset_state();
    zvp_ui_overlay_lut_drawer_reset_state();
}
