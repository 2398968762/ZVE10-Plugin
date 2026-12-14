#include "zvp_ui_internal.h"
#include <stdio.h>
#include <string.h>

typedef struct zvp_mini_overlay_ctx {
    lv_obj_t *mini_win;
    lv_obj_t *btn_mini_prev;
    lv_obj_t *btn_mini_play;
    lv_obj_t *lbl_mini_play;
    lv_obj_t *btn_mini_next;
} zvp_mini_overlay_ctx_t;

static zvp_mini_overlay_ctx_t s_mini;

static void on_mini_prev_clicked(lv_event_t *e)
{
    (void)e;
    zvp_ui_sound_trigger_step(zvp_runtime_get(), -1, "touch_mini");
}

static void on_mini_next_clicked(lv_event_t *e)
{
    (void)e;
    zvp_ui_sound_trigger_step(zvp_runtime_get(), 1, "touch_mini");
}

static void on_mini_play_clicked(lv_event_t *e)
{
    (void)e;
    zvp_ui_sound_trigger_play(zvp_runtime_get(), "touch_mini");
}

void zvp_ui_overlay_mini_build(zvp_ui_t *ui, lv_obj_t *scr)
{
    (void)ui;
    memset(&s_mini, 0, sizeof(s_mini));

    s_mini.mini_win = lv_obj_create(scr);
    lv_obj_set_pos(s_mini.mini_win, ZVP_MINI_WIDGET_X, ZVP_MINI_WIDGET_Y);
    lv_obj_set_size(s_mini.mini_win, ZVP_MINI_WIDGET_W, ZVP_MINI_WIDGET_H);
    lv_obj_set_style_bg_color(s_mini.mini_win, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(s_mini.mini_win, 165, 0);
    lv_obj_set_style_border_color(s_mini.mini_win, ZVP_COLOR_WHITE, 0);
    lv_obj_set_style_border_width(s_mini.mini_win, 1, 0);
    lv_obj_set_style_border_opa(s_mini.mini_win, 180, 0);
    lv_obj_set_style_radius(s_mini.mini_win, 10, 0);
    lv_obj_set_style_shadow_width(s_mini.mini_win, 0, 0);
    lv_obj_set_style_pad_all(s_mini.mini_win, 4, 0);
    lv_obj_set_style_pad_column(s_mini.mini_win, 4, 0);
    lv_obj_set_flex_flow(s_mini.mini_win, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_mini.mini_win, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollbar_mode(s_mini.mini_win, LV_SCROLLBAR_MODE_OFF);
    lv_obj_clear_flag(s_mini.mini_win, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(s_mini.mini_win, LV_OBJ_FLAG_CLICKABLE);

    s_mini.btn_mini_prev = lv_button_create(s_mini.mini_win);
    lv_obj_set_size(s_mini.btn_mini_prev, 38, 36);
    zvp_ui_style_mono_btn(s_mini.btn_mini_prev);
    lv_obj_add_event_cb(s_mini.btn_mini_prev, on_mini_prev_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *mp_lbl = zvp_ui_make_label(s_mini.btn_mini_prev, "<", &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_center(mp_lbl);

    s_mini.btn_mini_play = lv_button_create(s_mini.mini_win);
    lv_obj_set_size(s_mini.btn_mini_play, 154, 36);
    zvp_ui_style_mono_btn(s_mini.btn_mini_play);
    lv_obj_set_style_pad_hor(s_mini.btn_mini_play, 4, 0);
    lv_obj_add_event_cb(s_mini.btn_mini_play, on_mini_play_clicked, LV_EVENT_CLICKED, NULL);
    s_mini.lbl_mini_play = zvp_ui_make_label(s_mini.btn_mini_play, ZVP_TR("播放", "Play", "Phát"), &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_set_width(s_mini.lbl_mini_play, 144);
    lv_label_set_long_mode(s_mini.lbl_mini_play, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(s_mini.lbl_mini_play, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(s_mini.lbl_mini_play);

    s_mini.btn_mini_next = lv_button_create(s_mini.mini_win);
    lv_obj_set_size(s_mini.btn_mini_next, 38, 36);
    zvp_ui_style_mono_btn(s_mini.btn_mini_next);
    lv_obj_add_event_cb(s_mini.btn_mini_next, on_mini_next_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *mn_lbl = zvp_ui_make_label(s_mini.btn_mini_next, ">", &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_center(mn_lbl);

    lv_obj_add_flag(s_mini.mini_win, LV_OBJ_FLAG_HIDDEN);
}

void zvp_ui_overlay_mini_refresh(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    (void)ui;
    if (!rt || !s_mini.lbl_mini_play) return;

    const char *cur_snd = rt->sound.selected_name[0] ? rt->sound.selected_name : ZVP_TR("内置: 苏哈", "Built-in: Suha", "Có sẵn: Suha");
    char mini_txt[80];
    const char *short_name = cur_snd;
    const char *builtin_pfx = ZVP_TR("内置: ", "Built-in: ", "Có sẵn: ");
    size_t pfx_len = strlen(builtin_pfx);
    if (strncmp(cur_snd, builtin_pfx, pfx_len) == 0) {
        short_name = cur_snd + pfx_len;
    }
    snprintf(mini_txt, sizeof(mini_txt), ZVP_TR("播: %s", "Play: %s", "Phát: %s"), short_name);
    size_t mlen = strlen(mini_txt);
    if (mlen > 0u) {
        size_t pos = mlen - 1u;
        while (pos > 0u && ((unsigned char)mini_txt[pos] & 0xC0u) == 0x80u) {
            pos--;
        }
        unsigned char lead = (unsigned char)mini_txt[pos];
        size_t need = (lead < 0x80u) ? 1u : (lead < 0xE0u) ? 2u : (lead < 0xF0u) ? 3u : 4u;
        if (mlen - pos < need) {
            mini_txt[pos] = '\0';
        }
    }
    lv_label_set_text(s_mini.lbl_mini_play, mini_txt);
}

void zvp_ui_overlay_mini_sync(zvp_ui_t *ui, bool show_mini)
{
    (void)ui;
    if (!s_mini.mini_win) return;
    if (show_mini) {
        lv_obj_clear_flag(s_mini.mini_win, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_mini.mini_win, LV_OBJ_FLAG_HIDDEN);
    }
}
