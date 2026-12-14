#ifndef ZVP_UI_INTERNAL_H
#define ZVP_UI_INTERNAL_H

#include "zvp_runtime.h"
#include "zvp_i18n.h"
#include "zvp_pb_focus.h"

/* 在 src/zvp_font_zh24.c / zh20.c / zh18.c 中导出的全字符集抗锯齿中文字体及 LUT 图标字体 */
extern const lv_font_t zvp_font_zh24;
extern const lv_font_t zvp_font_zh20;
extern const lv_font_t zvp_font_zh18;
extern const lv_font_t zvp_font_lut_icons;
extern const lv_font_t zvp_font_lut_top_icons;

/* 单色极简高透明浮窗视觉常量 */
#define ZVP_COLOR_BG_BLACK     lv_color_hex(0x000000)
#define ZVP_COLOR_WHITE        lv_color_hex(0xFFFFFF)
#define ZVP_COLOR_TEXT_SUB     lv_color_hex(0xDCDCDC)
#define ZVP_COLOR_TEXT_SUB_B1  lv_color_hex(0xDDDDDD)
#define ZVP_COLOR_TEXT_DIS     lv_color_hex(0x888888)
#define ZVP_COLOR_FOCUS_AMBER  lv_color_hex(0xFFAA00)
#define ZVP_OPA_PANEL_BG       122 /* rgba(0,0,0,0.48) */
#define ZVP_OPA_CARD_BG        86  /* rgba(0,0,0,0.34) */
#define ZVP_OPA_BTN_ACTIVE     88
#define ZVP_OPA_BTN_IDLE       36
#define ZVP_OPA_BORDER_NORM    110
#define ZVP_OPA_BORDER_FOCUS   255
#define ZVP_OPA_HUD_LIGHT      68  /* B1 顶栏/左栏/收藏浮键 27% 极轻暗膜 */
#define ZVP_OPA_HUD_DOCK       119 /* B1 底栏/刻度条 47% 暗膜 */
#define ZVP_OPA_ITEM_ACTIVE    34  /* 无框选中轻白底 */
#define ZVP_OPA_DIVIDER        68  /* B1 1px 分割线 */

/**
 * 页面虚表接口（零堆分配，全部挂载于只读表 k_page_ops[]）
 */
typedef struct zvp_ui_page_ops {
    void       (*build)(zvp_ui_t *ui, lv_obj_t *page);
    void       (*build_layers)(zvp_ui_t *ui, lv_obj_t *scr);
    lv_obj_t * (*get_initial_focus)(zvp_ui_t *ui, zvp_runtime_t *rt);
    void       (*on_enter)(zvp_ui_t *ui, zvp_runtime_t *rt);
    bool       (*handle_modal_key)(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask);
    bool       (*on_key)(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask);
    void       (*refresh)(zvp_ui_t *ui, zvp_runtime_t *rt);
    void       (*sync_overlay)(zvp_ui_t *ui, const zvp_runtime_t *rt, bool menu_visible, bool active);
    void       (*reset_state)(zvp_ui_t *ui);
} zvp_ui_page_ops_t;

/* 通用样式与控件构造辅助函数（zvp_ui_widgets.c） */
void      zvp_ui_style_glass_panel(lv_obj_t *obj, int32_t radius);
void      zvp_ui_style_mono_btn(lv_obj_t *btn);
void      zvp_ui_style_action_card(lv_obj_t *card);
void      zvp_ui_style_fine_tile(lv_obj_t *obj);
void      zvp_ui_style_frameless_item(lv_obj_t *btn);
lv_obj_t *zvp_ui_create_card(lv_obj_t *parent, int32_t w, int32_t h);
lv_obj_t *zvp_ui_create_click_card(lv_obj_t *parent, int32_t w, int32_t h);
lv_obj_t *zvp_ui_make_label(lv_obj_t *parent, const char *txt, const lv_font_t *font, lv_color_t color);
lv_obj_t *zvp_ui_make_state_badge(lv_obj_t *parent, int32_t w, int32_t h, const char *init_txt, lv_obj_t **out_lbl);
void      zvp_ui_make_pm_option_row(lv_obj_t *page,
                                    uint32_t row_idx,
                                    const char *title,
                                    bool has_pm,
                                    lv_event_cb_t row_cb,
                                    lv_event_cb_t pm_cb,
                                    lv_obj_t **out_btn,
                                    lv_obj_t **out_badge,
                                    lv_obj_t **out_badge_lbl);
void      zvp_ui_set_label_if_changed(lv_obj_t *lbl, const char *txt);
void      zvp_ui_set_badge_checked(lv_obj_t *badge, lv_obj_t *lbl, bool checked, const char *txt);
void      zvp_ui_set_focus_obj(zvp_ui_t *ui, lv_obj_t *target);
void      zvp_ui_format_safety_frac(uint32_t numer, uint32_t denom, char *out, size_t out_sz);

/* 跨页面/悬浮窗共享操作 */
void zvp_ui_sound_trigger_step(zvp_runtime_t *rt, int delta, const char *src);
void zvp_ui_sound_trigger_play(zvp_runtime_t *rt, const char *src);
void zvp_ui_lut_trigger_preview_slot(zvp_runtime_t *rt, uint32_t sel, bool flush_now, const char *src);

/* 独立悬浮窗与遮罩 */
void zvp_ui_overlay_aspect_build(zvp_ui_t *ui, lv_obj_t *scr);
void zvp_ui_overlay_aspect_sync(zvp_ui_t *ui, const zvp_runtime_t *rt, bool show);

/* 回放对焦框 (overlay_pb_focus.c) */
void zvp_ui_overlay_pb_focus_build(zvp_ui_t *ui, lv_obj_t *scr);
void zvp_ui_overlay_pb_focus_sync(zvp_ui_t *ui, bool show, int x, int y, int w, int h);

void zvp_ui_overlay_mini_build(zvp_ui_t *ui, lv_obj_t *scr);
void zvp_ui_overlay_mini_refresh(zvp_ui_t *ui, const zvp_runtime_t *rt);
void zvp_ui_overlay_mini_sync(zvp_ui_t *ui, bool show_mini);

#if ZVP_FEAT_SAFETY_SHUTTER
void zvp_ui_safety_toast_build(zvp_ui_t *ui, lv_obj_t *scr);
void zvp_ui_safety_toast_hide(zvp_ui_t *ui);
#endif

void zvp_ui_overlay_palette_build(zvp_ui_t *ui, lv_obj_t *scr);
void zvp_ui_overlay_palette_refresh(zvp_ui_t *ui, const zvp_runtime_t *rt);
bool zvp_ui_overlay_palette_picker_open(bool show_pal);
void zvp_ui_overlay_palette_sync(zvp_ui_t *ui, bool show_pal, bool show_pal_picker);
void zvp_ui_overlay_palette_reset_state(void);

/* 独立左滑滤镜抽屉 (overlay_lut_drawer.c) */
void zvp_ui_overlay_lut_drawer_build(zvp_ui_t *ui, lv_obj_t *scr);
void zvp_ui_overlay_lut_drawer_on_open(zvp_ui_t *ui, zvp_runtime_t *rt);
void zvp_ui_overlay_lut_drawer_refresh(zvp_ui_t *ui, zvp_runtime_t *rt);
void zvp_ui_overlay_lut_drawer_sync(zvp_ui_t *ui, zvp_runtime_t *rt, bool open);
bool zvp_ui_overlay_lut_drawer_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask);
void zvp_ui_overlay_lut_drawer_reset_state(void);

/* 各一级页面虚表定义 */
extern const zvp_ui_page_ops_t g_zvp_ui_page_color_cal;
extern const zvp_ui_page_ops_t g_zvp_ui_page_hires;
extern const zvp_ui_page_ops_t g_zvp_ui_page_sound;
extern const zvp_ui_page_ops_t g_zvp_ui_page_aspect;
extern const zvp_ui_page_ops_t g_zvp_ui_page_zoom_lever;
#if ZVP_FEAT_CRAW
extern const zvp_ui_page_ops_t g_zvp_ui_page_craw;
#endif
#if ZVP_FEAT_SAFETY_SHUTTER
extern const zvp_ui_page_ops_t g_zvp_ui_page_safety;
#endif
#if ZVP_FEAT_FOCUS_BRACKET
extern const zvp_ui_page_ops_t g_zvp_ui_page_focus_bracket;
#endif
extern const zvp_ui_page_ops_t g_zvp_ui_page_settings;

#endif /* ZVP_UI_INTERNAL_H */
