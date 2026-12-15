#define _GNU_SOURCE
#include "zvp_runtime.h"
#include "zvp_module.h"
#include "zvp_capture_probe.h"
#include "zvp_pb_focus.h"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#if defined(__linux__)
#include <sys/syscall.h>
#endif

#if defined(__arm__) && !defined(ZVP_HOST_TEST)
__asm__(".symver dlsym, dlsym@GLIBC_2.4");
#endif

static zvp_runtime_t g_rt;

static long zvp_gettid(void)
{
#if defined(__linux__) && defined(SYS_gettid)
    return (long)syscall(SYS_gettid);
#else
    return 1L;
#endif
}

static uint32_t parse_u32_simple(const char *s)
{
    if (!s || !s[0]) return 0;
    uint32_t base = 10u;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        base = 16u;
        s += 2;
    }
    uint32_t val = 0;
    while (*s) {
        char c = *s++;
        uint32_t d = 0xFFu;
        if (c >= '0' && c <= '9') d = (uint32_t)(c - '0');
        else if (base == 16u && c >= 'a' && c <= 'f') d = (uint32_t)(c - 'a' + 10);
        else if (base == 16u && c >= 'A' && c <= 'F') d = (uint32_t)(c - 'A' + 10);
        else break;
        val = val * base + d;
    }
    return val;
}

zvp_runtime_t *zvp_runtime_get(void)
{
    return &g_rt;
}

static inline bool should_bypass_all(void)
{
    return g_rt.boot_tripped || (g_rt.boot_evaluated && !g_rt.plugin_active);
}

bool zvp_runtime_is_bypassed(void)
{
    return should_bypass_all();
}

bool zvp_runtime_is_power_quiescing(void)
{
    return __atomic_load_n(&g_rt.shutting_down, __ATOMIC_ACQUIRE) ||
           __atomic_load_n(&g_rt.power_off_seen, __ATOMIC_ACQUIRE);
}

bool zvp_runtime_should_handle_native_touch(void)
{
    return g_rt.plugin_active && !zvp_runtime_is_power_quiescing() && !should_bypass_all() &&
           g_rt.native_menu_touch_enabled &&
           !g_rt.input.menu_visible && !g_rt.input.lut_drawer_open &&
           !g_rt.input.mini_touch_active &&
           !g_rt.input.edge_watch_active && !g_rt.input.edge_swipe_consumed_until_up;
}

static int plat_bg_read_file(const char *path, void *buf, size_t cap, size_t *out_len)
{
    if (!path || !buf || cap == 0u) {
        return -1;
    }
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        return -1;
    }
    ssize_t n = read(fd, buf, cap);
    close(fd);
    if (n < 0) {
        return -1;
    }
    if (out_len) {
        *out_len = (size_t)n;
    }
    return 0;
}

static int plat_bg_write_file(const char *path, const void *buf, size_t len)
{
    if (!path || (!buf && len > 0u)) {
        return -1;
    }
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        return -1;
    }
    ssize_t wr = (len > 0u) ? write(fd, buf, len) : 0;
    (void)fsync(fd);
    close(fd);
    return (wr == (ssize_t)len) ? 0 : -1;
}

static int plat_bg_unlink_file(const char *path)
{
    return path ? unlink(path) : -1;
}

static const zvp_boot_guard_ops_t s_bg_ops = {
    plat_bg_read_file,
    plat_bg_write_file,
    plat_bg_unlink_file
};

#define ZVP_PREFS_PATH       "/tmp/zvp_prefs.bin"
#define ZVP_PREFS_MAGIC      0x5A565031u
#define ZVP_PREFS_VERSION_V1 1u
#define ZVP_PREFS_VERSION_V2 2u
#define ZVP_PREFS_VERSION_V3 3u
#define ZVP_PREFS_VERSION_V4 4u
#define ZVP_PREFS_VERSION_V5 5u
#define ZVP_PREFS_VERSION_V6 6u
#define ZVP_PREFS_VERSION_V7 7u
#define ZVP_PREFS_VERSION_V8 8u
#define ZVP_PREFS_VERSION_V9 9u
#define ZVP_PREFS_VERSION_V10 10u
#define ZVP_PREFS_VERSION_V11 11u
#define ZVP_PREFS_VERSION_V12 12u
#define ZVP_PREFS_VERSION    13u

typedef struct zvp_prefs_disk_v1 {
    uint32_t magic;
    uint32_t version;
    uint8_t  wifi5g_enabled;
    uint8_t  selected_channel;
    uint8_t  c1_mode;
    uint8_t  auto_flip;
    uint8_t  orig_saved;
    uint8_t  orig_nvram_go;
    uint8_t  orig_nvram_sta;
    uint8_t  orig_band_menu;
    uint8_t  orig_ap_ch_band[2];
    uint8_t  reserved[2];
} zvp_prefs_disk_v1_t;

typedef struct zvp_prefs_disk_v2 {
    uint32_t magic;
    uint32_t version;
    uint8_t  wifi5g_enabled;
    uint8_t  selected_channel;
    uint8_t  c1_mode;
    uint8_t  auto_flip;
    uint8_t  orig_saved;
    uint8_t  orig_nvram_go;
    uint8_t  orig_nvram_sta;
    uint8_t  orig_band_menu;
    uint8_t  orig_ap_ch_band[2];
    uint8_t  shutter_sound_enabled;
    uint8_t  mini_widget_enabled;
    char     sound_name[ZVP_SOUND_NAME_LEN];
} zvp_prefs_disk_v2_t;

typedef struct zvp_prefs_disk_v3 {
    uint32_t magic;
    uint32_t version;
    uint8_t  wifi5g_enabled;
    uint8_t  selected_channel;
    uint8_t  c1_mode;
    uint8_t  auto_flip;
    uint8_t  orig_saved;
    uint8_t  orig_nvram_go;
    uint8_t  orig_nvram_sta;
    uint8_t  orig_band_menu;
    uint8_t  orig_ap_ch_band[2];
    uint8_t  shutter_sound_enabled;
    uint8_t  mini_widget_enabled;
    char     sound_name[ZVP_SOUND_NAME_LEN];
    uint8_t  aspect_enabled;
    uint8_t  aspect_preset;
    uint8_t  aspect_style;
    uint8_t  aspect_guide;
    uint8_t  aspect_par_mode;
    uint8_t  aspect_reserved[3];
} zvp_prefs_disk_v3_t;

typedef struct zvp_prefs_disk_v4 {
    uint32_t magic;
    uint32_t version;
    uint8_t  wifi5g_enabled;
    uint8_t  selected_channel;
    uint8_t  c1_mode;
    uint8_t  auto_flip;
    uint8_t  orig_saved;
    uint8_t  orig_nvram_go;
    uint8_t  orig_nvram_sta;
    uint8_t  orig_band_menu;
    uint8_t  orig_ap_ch_band[2];
    uint8_t  shutter_sound_enabled;
    uint8_t  mini_widget_enabled;
    char     sound_name[ZVP_SOUND_NAME_LEN];
    uint8_t  aspect_enabled;
    uint8_t  aspect_preset;
    uint8_t  aspect_style;
    uint8_t  aspect_guide;
    uint8_t  aspect_par_mode;
    uint8_t  aspect_reserved[3];
    uint8_t  palette_enabled;
    uint8_t  palette_mode;
    int16_t  palette_style_x10;
    int16_t  palette_style_y10;
    int16_t  palette_wb_x10;
    int16_t  palette_wb_y10;
    uint16_t palette_reserved;
} zvp_prefs_disk_v4_t;

typedef struct zvp_prefs_disk_v6 {
    uint32_t magic;
    uint32_t version;
    uint8_t  wifi5g_enabled;
    uint8_t  selected_channel;
    uint8_t  c1_mode;
    uint8_t  auto_flip;
    uint8_t  orig_saved;
    uint8_t  orig_nvram_go;
    uint8_t  orig_nvram_sta;
    uint8_t  orig_band_menu;
    uint8_t  orig_ap_ch_band[2];
    uint8_t  shutter_sound_enabled;
    uint8_t  mini_widget_enabled;
    char     sound_name[ZVP_SOUND_NAME_LEN];
    uint8_t  aspect_enabled;
    uint8_t  aspect_preset;
    uint8_t  aspect_style;
    uint8_t  aspect_guide;
    uint8_t  aspect_par_mode;
    uint8_t  aspect_reserved[3];
    uint8_t  palette_enabled;
    uint8_t  palette_mode;
    int16_t  palette_style_x10;
    int16_t  palette_style_y10;
    int16_t  palette_wb_x10;
    int16_t  palette_wb_y10;
    uint16_t palette_reserved;
    uint8_t  zoom_w_func;
    uint8_t  zoom_t_func;
    uint8_t  zoom_reserved[2];
} zvp_prefs_disk_v6_t;

typedef struct zvp_prefs_disk_v7 {
    uint32_t magic;
    uint32_t version;
    uint8_t  wifi5g_enabled;
    uint8_t  selected_channel;
    uint8_t  c1_mode;
    uint8_t  auto_flip;
    uint8_t  orig_saved;
    uint8_t  orig_nvram_go;
    uint8_t  orig_nvram_sta;
    uint8_t  orig_band_menu;
    uint8_t  orig_ap_ch_band[2];
    uint8_t  shutter_sound_enabled;
    uint8_t  mini_widget_enabled;
    char     sound_name[ZVP_SOUND_NAME_LEN];
    uint8_t  aspect_enabled;
    uint8_t  aspect_preset;
    uint8_t  aspect_style;
    uint8_t  aspect_guide;
    uint8_t  aspect_par_mode;
    uint8_t  aspect_reserved[3];
    uint8_t  palette_enabled;
    uint8_t  palette_mode;
    int16_t  palette_style_x10;
    int16_t  palette_style_y10;
    int16_t  palette_wb_x10;
    int16_t  palette_wb_y10;
    uint16_t palette_reserved;
    uint8_t  zoom_w_func;
    uint8_t  zoom_t_func;
    uint8_t  zoom_reserved[2];
    uint8_t  hires_mode;
    uint8_t  opengate_mode;
    uint8_t  hires_reserved[2];
} zvp_prefs_disk_v7_t;

typedef struct zvp_prefs_disk_v8 {
    uint32_t magic;
    uint32_t version;
    uint8_t  wifi5g_enabled;
    uint8_t  selected_channel;
    uint8_t  c1_mode;
    uint8_t  auto_flip;
    uint8_t  orig_saved;
    uint8_t  orig_nvram_go;
    uint8_t  orig_nvram_sta;
    uint8_t  orig_band_menu;
    uint8_t  orig_ap_ch_band[2];
    uint8_t  shutter_sound_enabled;
    uint8_t  mini_widget_enabled;
    char     sound_name[ZVP_SOUND_NAME_LEN];
    uint8_t  aspect_enabled;
    uint8_t  aspect_preset;
    uint8_t  aspect_style;
    uint8_t  aspect_guide;
    uint8_t  aspect_par_mode;
    uint8_t  aspect_reserved[3];
    uint8_t  palette_enabled;
    uint8_t  palette_mode;
    int16_t  palette_style_x10;
    int16_t  palette_style_y10;
    int16_t  palette_wb_x10;
    int16_t  palette_wb_y10;
    uint16_t palette_reserved;
    uint8_t  zoom_w_func;
    uint8_t  zoom_t_func;
    uint8_t  zoom_reserved[2];
    uint8_t  hires_mode;
    uint8_t  opengate_mode;
    uint8_t  hires_reserved[2];
    uint8_t  zoom_bk_saved;
    uint8_t  zoom_bk_orig[4];
    uint8_t  zoom_bk_reserved[3];
} zvp_prefs_disk_v8_t;

typedef struct zvp_prefs_disk_v9 {
    uint32_t magic;
    uint32_t version;
    uint8_t  wifi5g_enabled;
    uint8_t  selected_channel;
    uint8_t  c1_mode;
    uint8_t  auto_flip;
    uint8_t  orig_saved;
    uint8_t  orig_nvram_go;
    uint8_t  orig_nvram_sta;
    uint8_t  orig_band_menu;
    uint8_t  orig_ap_ch_band[2];
    uint8_t  shutter_sound_enabled;
    uint8_t  mini_widget_enabled;
    char     sound_name[ZVP_SOUND_NAME_LEN];
    uint8_t  aspect_enabled;
    uint8_t  aspect_preset;
    uint8_t  aspect_style;
    uint8_t  aspect_guide;
    uint8_t  aspect_par_mode;
    uint8_t  aspect_reserved[3];
    uint8_t  palette_enabled;
    uint8_t  palette_mode;
    int16_t  palette_style_x10;
    int16_t  palette_style_y10;
    int16_t  palette_wb_x10;
    int16_t  palette_wb_y10;
    uint16_t palette_reserved;
    uint8_t  zoom_w_func;
    uint8_t  zoom_t_func;
    uint8_t  zoom_reserved[2];
    uint8_t  hires_mode;
    uint8_t  opengate_mode;
    uint8_t  hires_reserved[2];
    uint8_t  zoom_bk_saved;
    uint8_t  zoom_bk_orig[4];
    uint8_t  zoom_bk_reserved[3];
    uint8_t  safety_preset;
    uint8_t  safety_steady_idx;
    uint8_t  safety_action_idx;
    uint8_t  safety_manual_focal_idx;
    uint8_t  safety_mult_idx;
    uint8_t  safety_crop_15x;
    uint8_t  safety_unused_movie_en;
    uint8_t  safety_unused_movie_idx;
    uint8_t  safety_hotkey;
    uint8_t  safety_reserved[3];
} zvp_prefs_disk_v9_t;

/* v11 布局快照：v12 追加 pb_focus_enabled 后必须原样保留，
 * 否则读取 v11 配置时会因长度不符被判非法，用户设置全部丢失。 */
typedef struct zvp_prefs_disk_v11 {
    uint32_t magic;
    uint32_t version;
    uint8_t  wifi5g_enabled;
    uint8_t  selected_channel;
    uint8_t  c1_mode;
    uint8_t  auto_flip;
    uint8_t  orig_saved;
    uint8_t  orig_nvram_go;
    uint8_t  orig_nvram_sta;
    uint8_t  orig_band_menu;
    uint8_t  orig_ap_ch_band[2];
    uint8_t  shutter_sound_enabled;
    uint8_t  mini_widget_enabled;
    char     sound_name[ZVP_SOUND_NAME_LEN];
    uint8_t  aspect_enabled;
    uint8_t  aspect_preset;
    uint8_t  aspect_style;
    uint8_t  aspect_guide;
    uint8_t  aspect_par_mode;
    uint8_t  aspect_reserved[3];
    uint8_t  palette_enabled;
    uint8_t  palette_mode;
    int16_t  palette_style_x10;
    int16_t  palette_style_y10;
    int16_t  palette_wb_x10;
    int16_t  palette_wb_y10;
    uint16_t palette_reserved;
    uint8_t  zoom_w_func;
    uint8_t  zoom_t_func;
    uint8_t  zoom_reserved[2];
    uint8_t  hires_mode;
    uint8_t  opengate_mode;
    uint8_t  hires_reserved[2];
    uint8_t  zoom_bk_saved;
    uint8_t  zoom_bk_orig[4];
    uint8_t  zoom_bk_reserved[3];
    uint8_t  safety_preset;
    uint8_t  safety_steady_idx;
    uint8_t  safety_action_idx;
    uint8_t  safety_manual_focal_idx;
    uint8_t  safety_mult_idx;
    uint8_t  safety_crop_15x;
    uint8_t  safety_unused_movie_en;
    uint8_t  safety_unused_movie_idx;
    uint8_t  safety_hotkey;
    uint8_t  safety_reserved[3];
    uint16_t fb_shot_count;
    uint8_t  fb_step_size;
    uint8_t  fb_direction;
    uint16_t fb_settle_ms;
    uint8_t  fb_focus_method;
    uint8_t  fb_shutter_mode;
    uint8_t  fb_auto_switch_mf;
    uint8_t  fb_reserved[3];
} zvp_prefs_disk_v11_t;

/* v12 布局快照：v13 在末尾追加胶片包围槽位后必须原样保留，
 * 保证已落盘 v12 文件仍按精确长度通过校验并迁移 */
typedef struct zvp_prefs_disk_v12 {
    zvp_prefs_disk_v11_t v11;
    uint8_t  pb_focus_enabled;   /* 回放对焦框总开关，缺省（旧版文件）= 开启 */
    uint8_t  pb_reserved[3];     /* 对齐到 4 字节，保持后续追加空间 */
} zvp_prefs_disk_v12_t;

_Static_assert(sizeof(zvp_prefs_disk_v12_t) == sizeof(zvp_prefs_disk_v11_t) + 4u,
               "v12 prefs must only append 4 bytes after the v11 layout");

typedef struct zvp_prefs_disk {
    uint32_t magic;
    uint32_t version;
    uint8_t  wifi5g_enabled;
    uint8_t  selected_channel;
    uint8_t  c1_mode;
    uint8_t  auto_flip;
    uint8_t  orig_saved;
    uint8_t  orig_nvram_go;
    uint8_t  orig_nvram_sta;
    uint8_t  orig_band_menu;
    uint8_t  orig_ap_ch_band[2];
    uint8_t  shutter_sound_enabled;
    uint8_t  mini_widget_enabled;
    char     sound_name[ZVP_SOUND_NAME_LEN];
    uint8_t  aspect_enabled;
    uint8_t  aspect_preset;
    uint8_t  aspect_style;
    uint8_t  aspect_guide;
    uint8_t  aspect_par_mode;
    uint8_t  aspect_reserved[3];
    uint8_t  palette_enabled;
    uint8_t  palette_mode;
    int16_t  palette_style_x10;
    int16_t  palette_style_y10;
    int16_t  palette_wb_x10;
    int16_t  palette_wb_y10;
    uint16_t palette_reserved;
    uint8_t  zoom_w_func;
    uint8_t  zoom_t_func;
    uint8_t  zoom_reserved[2];
    uint8_t  hires_mode;
    uint8_t  opengate_mode;
    uint8_t  hires_reserved[2];
    uint8_t  zoom_bk_saved;
    /* 虚拟槽位原厂备份值：0/1 = C4 (0x150103A0)，2/3 = 槽B (0x150103B0)，
     * 4/5 = 槽C (0x150104C0)，各占 still/movie。旧版文件这 4 字节里只有前 4 项，
     * 后两项落在原 reserved 区（恒为 0 = NotSet），总大小不变、无需升版本。 */
    uint8_t  zoom_bk_orig[6];
    uint8_t  zoom_bk_reserved[1];
    uint8_t  safety_preset;
    uint8_t  safety_steady_idx;
    uint8_t  safety_action_idx;
    uint8_t  safety_manual_focal_idx;
    uint8_t  safety_mult_idx;
    uint8_t  safety_crop_15x;
    uint8_t  safety_unused_movie_en;
    uint8_t  safety_unused_movie_idx;
    uint8_t  safety_hotkey;
    uint8_t  safety_reserved[3];
    uint16_t fb_shot_count;
    uint8_t  fb_step_size;
    uint8_t  fb_direction;
    uint16_t fb_settle_ms;
    uint8_t  fb_focus_method;
    uint8_t  fb_shutter_mode;
    uint8_t  fb_auto_switch_mf;
    uint8_t  fb_reserved[3];
    /* --- v12 追加区：只允许在末尾追加，禁止插入或重排 --- */
    uint8_t  pb_focus_enabled;   /* 回放对焦框总开关，缺省（旧版文件）= 开启 */
    uint8_t  pb_reserved[3];     /* 对齐到 4 字节，保持后续追加空间 */
    /* --- v13 追加区：只允许在末尾追加，禁止插入或重排 --- */
    int16_t  fbrk_slot_a;        /* 胶片包围槽位 A/B/C（武装开关绝不跨开机持久化） */
    int16_t  fbrk_slot_b;
    int16_t  fbrk_slot_c;        /* -1 = 2 张包围模式（无第 3 张） */
    uint8_t  fbrk_reserved[2];   /* 对齐到 4 字节，保持后续追加空间 */
} zvp_prefs_disk_t;

/* v13 只允许在 v12 末尾追加，布局必须严格包含关系（编译期兜底） */
_Static_assert(sizeof(zvp_prefs_disk_t) == sizeof(zvp_prefs_disk_v12_t) + 8u,
               "v13 prefs must only append 8 bytes after the v12 layout");

static size_t prefs_expected_size_for_version(uint32_t version)
{
    switch (version) {
        case ZVP_PREFS_VERSION_V1: return sizeof(zvp_prefs_disk_v1_t);
        case ZVP_PREFS_VERSION_V2: return sizeof(zvp_prefs_disk_v2_t);
        case ZVP_PREFS_VERSION_V3: return sizeof(zvp_prefs_disk_v3_t);
        case ZVP_PREFS_VERSION_V4: return sizeof(zvp_prefs_disk_v4_t);
        case ZVP_PREFS_VERSION_V5:
        case ZVP_PREFS_VERSION_V6: return sizeof(zvp_prefs_disk_v6_t);
        case ZVP_PREFS_VERSION_V7: return sizeof(zvp_prefs_disk_v7_t);
        case ZVP_PREFS_VERSION_V8: return sizeof(zvp_prefs_disk_v8_t);
        case ZVP_PREFS_VERSION_V9:  return sizeof(zvp_prefs_disk_v9_t);
        case ZVP_PREFS_VERSION_V10:
        case ZVP_PREFS_VERSION_V11: return sizeof(zvp_prefs_disk_v11_t);
        case ZVP_PREFS_VERSION_V12: return sizeof(zvp_prefs_disk_v12_t);
        case ZVP_PREFS_VERSION:     return sizeof(zvp_prefs_disk_t);
        default:                   return 0u;
    }
}

static bool prefs_is_valid_buf(const zvp_prefs_disk_t *cfg, ssize_t read_len)
{
    if (!cfg || read_len < (ssize_t)sizeof(zvp_prefs_disk_v1_t) || cfg->magic != ZVP_PREFS_MAGIC) {
        return false;
    }
    size_t exp = prefs_expected_size_for_version(cfg->version);
    if (exp == 0u) {
        return false;
    }
    if (cfg->version == ZVP_PREFS_VERSION_V1) {
        return read_len >= (ssize_t)sizeof(zvp_prefs_disk_v1_t);
    }
    return read_len == (ssize_t)exp;
}

void zvp_runtime_save_prefs(void)
{
    if (zvp_runtime_is_power_quiescing()) {
        return;
    }
    zvp_prefs_disk_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    /* 若已有同版本配置文件，先读入保留未编译特性模块的配置域，防止裁剪版保存时清空原配置 */
    int rfd = open(ZVP_PREFS_PATH, O_RDONLY);
    if (rfd >= 0) {
        zvp_prefs_disk_t existing;
        ssize_t rn = read(rfd, &existing, sizeof(existing));
        close(rfd);
        if (rn == (ssize_t)sizeof(existing) &&
            existing.magic == ZVP_PREFS_MAGIC &&
            existing.version == ZVP_PREFS_VERSION) {
            cfg = existing;
        }
    }
    cfg.magic = ZVP_PREFS_MAGIC;
    cfg.version = ZVP_PREFS_VERSION;
    cfg.wifi5g_enabled = g_rt.wifi.enabled ? 1u : 0u;
    cfg.selected_channel = ZVP_WIFI_CH_AUTO;
    cfg.c1_mode = (uint8_t)g_rt.input.c1_mode;
    cfg.auto_flip = g_rt.input.auto_flip ? 1u : 0u;
    cfg.orig_saved = g_rt.wifi.backup_initialized ? 1u : 0u;
    cfg.orig_nvram_go = g_rt.wifi.orig_nvram_go;
    cfg.orig_nvram_sta = g_rt.wifi.orig_nvram_sta;
    cfg.orig_band_menu = g_rt.wifi.orig_band_menu;
    cfg.orig_ap_ch_band[0] = g_rt.wifi.orig_ap_ch_band[0];
    cfg.orig_ap_ch_band[1] = g_rt.wifi.orig_ap_ch_band[1];
    cfg.shutter_sound_enabled = g_rt.shutter_sound_enabled ? 1u : 0u;
    cfg.mini_widget_enabled = g_rt.mini_widget_enabled ? 1u : 0u;
    cfg.pb_focus_enabled = g_rt.pb_focus_enabled ? 1u : 0u;
    cfg.pb_reserved[0] = g_rt.input.edge_swipe_enabled ? 0u : 1u;
    cfg.pb_reserved[1] = g_rt.input.fn_long_enabled ? 0u : 1u;
    snprintf(cfg.sound_name, sizeof(cfg.sound_name), "%s", g_rt.sound.selected_name);
    cfg.aspect_enabled = g_rt.aspect.enabled ? 1u : 0u;
    cfg.aspect_preset = g_rt.aspect.preset_idx;
    cfg.aspect_style = (uint8_t)g_rt.aspect.style;
    cfg.aspect_guide = (uint8_t)g_rt.aspect.guide;
    cfg.aspect_par_mode = (uint8_t)g_rt.aspect.par_mode;
    cfg.aspect_reserved[0] = g_rt.native_menu_touch_enabled ? 0u : 1u;
    cfg.aspect_reserved[1] = 0u; /* 保留位：原 Wi-Fi 调试 Shell 持久化标志，维持 zvp_prefs.bin 布局兼容 */
    cfg.palette_enabled = g_rt.palette.enabled ? 1u : 0u;
    cfg.palette_mode = (uint8_t)g_rt.palette.mode;
    cfg.palette_style_x10 = g_rt.palette.style_x10;
    cfg.palette_style_y10 = g_rt.palette.style_y10;
    cfg.palette_wb_x10 = g_rt.palette.wb_x10;
    cfg.palette_wb_y10 = g_rt.palette.wb_y10;
    cfg.zoom_w_func = (uint8_t)g_rt.input.zoom_w_func;
    cfg.zoom_t_func = (uint8_t)g_rt.input.zoom_t_func;
    cfg.hires_mode = (uint8_t)g_rt.hires.mode;
    cfg.opengate_mode = (uint8_t)g_rt.opengate.mode;
    cfg.zoom_bk_saved = g_rt.zoom_bk_captured ? 1u : 0u;
    memcpy(cfg.zoom_bk_orig, g_rt.zoom_bk_orig, sizeof(cfg.zoom_bk_orig));
#if ZVP_FEAT_SAFETY_SHUTTER
    cfg.safety_preset = (uint8_t)g_rt.safety.preset;
    cfg.safety_steady_idx = g_rt.safety.steady_speed_idx;
    cfg.safety_action_idx = g_rt.safety.action_speed_idx;
    cfg.safety_manual_focal_idx = g_rt.safety.manual_focal_idx;
    cfg.safety_mult_idx = g_rt.safety.mult_idx;
    cfg.safety_crop_15x = g_rt.safety.crop_15x ? 1u : 0u;
    cfg.safety_unused_movie_en = 0u;
    cfg.safety_unused_movie_idx = 0u;
    cfg.safety_hotkey = (uint8_t)g_rt.safety.hotkey;
#endif
#if ZVP_FEAT_FOCUS_BRACKET
    cfg.fb_shot_count = g_rt.fb.cfg.shot_count;
    cfg.fb_step_size = g_rt.fb.cfg.step_size;
    cfg.fb_direction = (uint8_t)g_rt.fb.cfg.direction;
    cfg.fb_settle_ms = g_rt.fb.cfg.settle_ms;
    cfg.fb_focus_method = (uint8_t)g_rt.fb.cfg.focus_method;
    cfg.fb_shutter_mode = (uint8_t)g_rt.fb.cfg.shutter_mode;
    cfg.fb_auto_switch_mf = g_rt.fb.cfg.auto_switch_mf ? 1u : 0u;
#endif
#if ZVP_FEAT_FILM_BRACKET
    /* 仅持久化 A/B/C 槽位选择；武装开关绝不跨开机持久化 */
    cfg.fbrk_slot_a = g_rt.fbrk.cfg.slot_a;
    cfg.fbrk_slot_b = g_rt.fbrk.cfg.slot_b;
    cfg.fbrk_slot_c = g_rt.fbrk.cfg.slot_c;
#endif

    int fd = open(ZVP_PREFS_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        (void)write(fd, &cfg, sizeof(cfg));
        close(fd);
    }
}

void zvp_runtime_reset_prefs(void)
{
    (void)unlink(ZVP_PREFS_PATH);
    (void)unlink(ZVP_SOUND_ACTIVE_BIN_PATH);
}

static uint8_t read_bk_byte(uint32_t bkid, uint8_t fallback)
{
    if (!g_rt.wifi.ops.backup_read) {
        return fallback;
    }
    uint32_t v = 0u;
    if (g_rt.wifi.ops.backup_read(bkid, &v) < 0) {
        return fallback;
    }
    return (uint8_t)(v & 0xFFu);
}

static int write_bk_byte(uint32_t bkid, uint8_t val)
{
    if (!g_rt.wifi.ops.backup_write) {
        return 0;
    }
    uint32_t v = (uint32_t)val;
    return (g_rt.wifi.ops.backup_write(ZVP_BKID_SUBSYS_SYS, bkid, &v) < 0) ? -1 : 0;
}

int zvp_runtime_sync_zoom_backup(void)
{
    if (!g_rt.wifi.ops.backup_read || !g_rt.wifi.ops.backup_write) {
        return 0;
    }
    /* 三个存活虚拟槽（C4 / B / C）的 Backup ID，顺序与 plan 槽位下标一致 */
    static const uint32_t k_slot_ids[ZVP_ZOOM_VSLOT_COUNT][2] = {
        { ZVP_BKID_KEY_C4_STILL,      ZVP_BKID_KEY_C4_MOVIE      },
        { ZVP_BKID_KEY_VSLOT_B_STILL, ZVP_BKID_KEY_VSLOT_B_MOVIE },
        { ZVP_BKID_KEY_VSLOT_C_STILL, ZVP_BKID_KEY_VSLOT_C_MOVIE },
    };

    if (!g_rt.zoom_bk_captured) {
        for (int i = 0; i < ZVP_ZOOM_VSLOT_COUNT; ++i) {
            g_rt.zoom_bk_orig[i * 2]     = read_bk_byte(k_slot_ids[i][0], ZVP_CUST_FID_NOT_SET);
            g_rt.zoom_bk_orig[i * 2 + 1] = read_bk_byte(k_slot_ids[i][1], ZVP_CUST_FID_NOT_SET);
        }
        g_rt.zoom_bk_captured = true;
        zvp_logf("zoom_bk orig: C4=%02x/%02x B=%02x/%02x C=%02x/%02x (AFMF=%02x/%02x C1=%02x/%02x)",
                 g_rt.zoom_bk_orig[0], g_rt.zoom_bk_orig[1],
                 g_rt.zoom_bk_orig[2], g_rt.zoom_bk_orig[3],
                 g_rt.zoom_bk_orig[4], g_rt.zoom_bk_orig[5],
                 read_bk_byte(ZVP_BKID_KEY_AFMF_STILL, 0xFFu), read_bk_byte(ZVP_BKID_KEY_AFMF_MOVIE, 0xFFu),
                 read_bk_byte(ZVP_BKID_KEY_C1_STILL, 0xFFu), read_bk_byte(ZVP_BKID_KEY_C1_MOVIE, 0xFFu));
    }

    zvp_zoom_slot_plan_t plan;
    zvp_zoom_build_slot_plan(g_rt.input.zoom_w_func, g_rt.input.zoom_t_func, &plan);

    int err = 0;
    for (int i = 0; i < ZVP_ZOOM_VSLOT_COUNT; ++i) {
        bool used = (plan.vslot_used & (uint8_t)(1u << i)) != 0u;
        uint8_t s_fid = used ? plan.vslot_still_fid[i] : g_rt.zoom_bk_orig[i * 2];
        uint8_t m_fid = used ? plan.vslot_movie_fid[i] : g_rt.zoom_bk_orig[i * 2 + 1];
        if (write_bk_byte(k_slot_ids[i][0], s_fid) != 0) err = -1;
        if (write_bk_byte(k_slot_ids[i][1], m_fid) != 0) err = -1;
    }

    zvp_logf("zoom_bk sync: w_kc=0x%x t_kc=0x%x used=0x%x "
             "C4=%02x/%02x B=%02x/%02x C=%02x/%02x rc=%d",
             (unsigned)plan.w_keycode, (unsigned)plan.t_keycode, (unsigned)plan.vslot_used,
             (plan.vslot_used & 1u) ? plan.vslot_still_fid[0] : g_rt.zoom_bk_orig[0],
             (plan.vslot_used & 1u) ? plan.vslot_movie_fid[0] : g_rt.zoom_bk_orig[1],
             (plan.vslot_used & 2u) ? plan.vslot_still_fid[1] : g_rt.zoom_bk_orig[2],
             (plan.vslot_used & 2u) ? plan.vslot_movie_fid[1] : g_rt.zoom_bk_orig[3],
             (plan.vslot_used & 4u) ? plan.vslot_still_fid[2] : g_rt.zoom_bk_orig[4],
             (plan.vslot_used & 4u) ? plan.vslot_movie_fid[2] : g_rt.zoom_bk_orig[5],
             err);
    return err;
}

int zvp_runtime_full_reset_cb(void *user_data)
{
    zvp_runtime_t *rt = (zvp_runtime_t *)user_data;
    if (!rt) {
        return -1;
    }

    zvp_ui_reset_state(&rt->ui);
    (void)zvp_bridge_restore_movie_rec_snapshot();
    rt->movie_sync_rc = 0;

    size_t mod_cnt = 0u;
    const zvp_module_t *const *mods = zvp_modules_get(&mod_cnt);
    int first_err = 0;
    for (size_t i = 0u; i < mod_cnt; ++i) {
        if (mods[i]->reset_factory) {
            int rc = mods[i]->reset_factory(rt);
            if (rc != 0) {
                zvp_logf("全量安全复位模块失败: mod=%s rc=%d", mods[i]->name, rc);
                if (first_err == 0) {
                    first_err = rc;
                }
            }
        }
    }

    zvp_runtime_reset_prefs();
    zvp_ui_sync_overlay(&rt->ui);
    if (first_err != 0) {
        return -1;
    }
    zvp_logf("全量安全复位完成: 已清除全部内核/内存修改、配置与持久化文件");
    return 0;
}

static void load_prefs_and_apply(void)
{
    int fd = open(ZVP_PREFS_PATH, O_RDONLY);
    if (fd < 0) {
        return;
    }
    zvp_prefs_disk_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    ssize_t n = read(fd, &cfg, sizeof(cfg));
    close(fd);
    if (!prefs_is_valid_buf(&cfg, n)) {
        return;
    }

    zvp_input_set_c1_mode(&g_rt.input,
                          (cfg.c1_mode == (uint8_t)ZVP_C1_MODE_LONG_PRESS)
                              ? ZVP_C1_MODE_LONG_PRESS
                              : ZVP_C1_MODE_SHORT_EXCLUSIVE);
    zvp_input_set_auto_flip(&g_rt.input, cfg.auto_flip != 0u);

    if (cfg.orig_saved) {
        if (cfg.orig_nvram_go >= 1u && cfg.orig_nvram_go <= 26u) {
            g_rt.wifi.orig_nvram_go = cfg.orig_nvram_go;
        }
        if (cfg.orig_nvram_sta >= 1u && cfg.orig_nvram_sta <= 26u) {
            g_rt.wifi.orig_nvram_sta = cfg.orig_nvram_sta;
        }
        g_rt.wifi.orig_band_menu = cfg.orig_band_menu ? 1u : 0u;
        g_rt.wifi.orig_ap_ch_band[0] = cfg.orig_ap_ch_band[0];
        g_rt.wifi.orig_ap_ch_band[1] = cfg.orig_ap_ch_band[1];
        g_rt.wifi.backup_initialized = true;
    }

    if (cfg.wifi5g_enabled) {
        (void)zvp_wifi5g_set_enabled(&g_rt.wifi, true);
    }

    if (cfg.version >= ZVP_PREFS_VERSION_V2) {
        g_rt.shutter_sound_enabled = (cfg.shutter_sound_enabled != 0u);
        g_rt.mini_widget_enabled = (cfg.mini_widget_enabled != 0u);
        cfg.sound_name[sizeof(cfg.sound_name) - 1u] = '\0';
        if (cfg.sound_name[0]) {
            (void)zvp_sound_select_by_name(&g_rt.sound, cfg.sound_name);
        }
    }
    /* 回放对焦框：v12 才有该字段，更旧的配置按默认「开启」处理 */
    g_rt.pb_focus_enabled = zvp_pb_focus_enabled_from_prefs(
        cfg.version >= ZVP_PREFS_VERSION_V12, cfg.pb_focus_enabled);
    zvp_pb_focus_set_enabled(g_rt.pb_focus_enabled);
    if (cfg.version >= ZVP_PREFS_VERSION_V12) {
        zvp_input_set_edge_swipe_enabled(&g_rt.input, cfg.pb_reserved[0] == 0u);
        zvp_input_set_fn_long_enabled(&g_rt.input, cfg.pb_reserved[1] == 0u);
    } else {
        zvp_input_set_edge_swipe_enabled(&g_rt.input, true);
        zvp_input_set_fn_long_enabled(&g_rt.input, true);
    }
    if (cfg.version >= ZVP_PREFS_VERSION_V3) {
        if (cfg.aspect_preset < ZVP_ASPECT_PRESET_COUNT) {
            zvp_aspect_select_preset(&g_rt.aspect, cfg.aspect_preset);
        }
        if (cfg.aspect_style < (uint8_t)ZVP_ASPECT_STYLE_COUNT) {
            g_rt.aspect.style = (zvp_aspect_style_t)cfg.aspect_style;
        }
        if (cfg.aspect_guide < (uint8_t)ZVP_ASPECT_GUIDE_COUNT) {
            g_rt.aspect.guide = (zvp_aspect_guide_t)cfg.aspect_guide;
        }
        if (cfg.aspect_par_mode < (uint8_t)ZVP_ASPECT_PAR_COUNT) {
            g_rt.aspect.par_mode = (zvp_aspect_par_mode_t)cfg.aspect_par_mode;
        }
        zvp_aspect_set_enabled(&g_rt.aspect, cfg.aspect_enabled != 0u);
        zvp_aspect_recompute(&g_rt.aspect, zvp_input_is_ui_rotated_180(&g_rt.input));
        g_rt.native_menu_touch_enabled = (cfg.aspect_reserved[0] == 0u);
        zvp_menu_touch_set_enabled(g_rt.native_menu_touch_enabled);
        (void)cfg.aspect_reserved[1];
    }
    if (cfg.version >= ZVP_PREFS_VERSION_V4) {
        zvp_palette_set_enabled(&g_rt.palette, cfg.palette_enabled != 0u);
        zvp_palette_set_mode(&g_rt.palette,
                             (cfg.palette_mode == (uint8_t)ZVP_PALETTE_MODE_WB)
                                 ? ZVP_PALETTE_MODE_WB
                                 : ZVP_PALETTE_MODE_STYLE);
        zvp_palette_set_coords(&g_rt.palette, ZVP_PALETTE_MODE_STYLE,
                               cfg.palette_style_x10, cfg.palette_style_y10);
        zvp_palette_set_coords(&g_rt.palette, ZVP_PALETTE_MODE_WB,
                               cfg.palette_wb_x10, cfg.palette_wb_y10);
    }
    if (cfg.version >= ZVP_PREFS_VERSION_V8 && cfg.zoom_bk_saved && !g_rt.zoom_bk_captured) {
        memcpy(g_rt.zoom_bk_orig, cfg.zoom_bk_orig, sizeof(g_rt.zoom_bk_orig));
        g_rt.zoom_bk_captured = true;
    }
    if (cfg.version >= ZVP_PREFS_VERSION_V5) {
        zvp_zoom_func_t wf = (cfg.version == ZVP_PREFS_VERSION_V5)
                                 ? zvp_zoom_migrate_v5_func(cfg.zoom_w_func)
                                 : (zvp_zoom_func_t)cfg.zoom_w_func;
        zvp_zoom_func_t tf = (cfg.version == ZVP_PREFS_VERSION_V5)
                                 ? zvp_zoom_migrate_v5_func(cfg.zoom_t_func)
                                 : (zvp_zoom_func_t)cfg.zoom_t_func;
        zvp_input_set_zoom_map(&g_rt.input, wf, tf);
        (void)zvp_runtime_sync_zoom_backup();
    }
    if (cfg.version >= ZVP_PREFS_VERSION_V7 &&
        cfg.hires_mode > (uint8_t)ZVP_HIRES_MODE_OFF &&
        cfg.hires_mode < (uint8_t)ZVP_HIRES_MODE_COUNT) {
        int hrc = zvp_hires_set_mode(&g_rt.hires, (zvp_hires_mode_t)cfg.hires_mode);
        zvp_logf("[hires] restore prefs -> mode=%u rc=%d msg=%s",
                 (unsigned)cfg.hires_mode, hrc, g_rt.hires.status_msg);
    }
    if (cfg.version >= ZVP_PREFS_VERSION_V7) {
        zvp_opengate_mode_t og_mode = zvp_opengate_sanitize_mode(cfg.opengate_mode);
        if (og_mode != ZVP_OPENGATE_MODE_OFF) {
            int ogrc = zvp_opengate_set_mode(&g_rt.opengate, og_mode);
            zvp_logf("[opengate] restore prefs -> mode=%u rc=%d msg=%s",
                     (unsigned)og_mode, ogrc, g_rt.opengate.status_msg);
        } else if (cfg.opengate_mode != (uint8_t)ZVP_OPENGATE_MODE_OFF) {
            g_rt.opengate.mode = ZVP_OPENGATE_MODE_OFF;
            zvp_logf("[opengate] legacy/invalid prefs mode=%u -> reset to OFF",
                     (unsigned)cfg.opengate_mode);
        }
    }
#if ZVP_FEAT_SAFETY_SHUTTER
    if (cfg.version >= ZVP_PREFS_VERSION_V9) {
        if (cfg.safety_preset < (uint8_t)ZVP_SAFETY_PRESET_COUNT) {
            g_rt.safety.preset = (zvp_safety_preset_t)cfg.safety_preset;
        }
        if ((size_t)cfg.safety_steady_idx < zvp_safety_speed_count()) {
            g_rt.safety.steady_speed_idx = cfg.safety_steady_idx;
        }
        if ((size_t)cfg.safety_action_idx < zvp_safety_speed_count()) {
            g_rt.safety.action_speed_idx = cfg.safety_action_idx;
        }
        if ((size_t)cfg.safety_manual_focal_idx < zvp_safety_focal_count()) {
            g_rt.safety.manual_focal_idx = cfg.safety_manual_focal_idx;
        }
        if ((size_t)cfg.safety_mult_idx < zvp_safety_mult_count()) {
            g_rt.safety.mult_idx = cfg.safety_mult_idx;
        }
        g_rt.safety.crop_15x = (cfg.safety_crop_15x != 0u);
        /* 已取消安全快门独立物理快捷键，恢复配置时强制清空并仅通过菜单或拨杆控制 */
        g_rt.safety.hotkey = ZVP_SAFETY_HK_OFF;
        zvp_input_set_safety_hotkey(&g_rt.input, 0u);
        int src = zvp_safety_apply(&g_rt.safety);
        zvp_logf("[safety] restore prefs -> preset=%u hk=%u rc=%d msg=%s",
                 (unsigned)g_rt.safety.preset,
                 (unsigned)g_rt.safety.hotkey, src, g_rt.safety.status_msg);
    }
#endif
#if ZVP_FEAT_FOCUS_BRACKET
    if (cfg.version >= ZVP_PREFS_VERSION_V10) {
        zvp_fb_config_t fcfg;
        zvp_fb_default_config(&fcfg);
        fcfg.shot_count     = cfg.fb_shot_count;
        fcfg.step_size      = cfg.fb_step_size;
        fcfg.direction      = (zvp_fb_dir_t)cfg.fb_direction;
        fcfg.settle_ms      = cfg.fb_settle_ms;
        fcfg.focus_method   = (cfg.version == ZVP_PREFS_VERSION_V10)
                            ? ZVP_FB_METHOD_AUTO
                            : (zvp_fb_focus_method_t)cfg.fb_focus_method;
        fcfg.shutter_mode   = (cfg.version == ZVP_PREFS_VERSION_V10)
                            ? ZVP_FB_SHUTTER_MODEL_EXEC
                            : (zvp_fb_shutter_mode_t)cfg.fb_shutter_mode;
        fcfg.auto_switch_mf = (cfg.fb_auto_switch_mf != 0u);
        zvp_fb_set_config(&g_rt.fb, &fcfg);
    }
#endif
#if ZVP_FEAT_FILM_BRACKET
    /* 胶片包围：v13 才有槽位配置；旧版按默认 A=1/B=2/C=3 处理，武装态始终从 IDLE 开始 */
    if (cfg.version >= ZVP_PREFS_VERSION) {
        zvp_fbrk_config_t fbrk_cfg;
        fbrk_cfg.slot_a = cfg.fbrk_slot_a;
        fbrk_cfg.slot_b = cfg.fbrk_slot_b;
        fbrk_cfg.slot_c = cfg.fbrk_slot_c;
        zvp_fbrk_set_config(&g_rt.fbrk, &fbrk_cfg);
    }
#endif
    if ((g_rt.shutter_sound_enabled || g_rt.mini_widget_enabled) && !g_rt.sound.prepared) {
        (void)zvp_sound_prepare_current(&g_rt.sound);
    }
}

int zvp_runtime_sync_palette(uint64_t now_ms, bool force)
{
#if ZVP_FEAT_FILM_BRACKET
    /* 胶片包围临时切槽期间：当前 SHM/硬件参数由包围状态机接管，
     * 禁止按 active_sel 重刷调色盘覆盖临时槽位 */
    if (zvp_fbrk_is_active(&g_rt.fbrk)) {
        return 0;
    }
#endif
    if (!zvp_palette_is_neutral(&g_rt.palette)) {
        if (g_rt.pal_last_base_sel != g_rt.lut.active_sel || !g_rt.lut.pal_override_active) {
            g_rt.palette.dirty = true;
        }
    } else if (g_rt.lut.pal_override_active) {
        g_rt.palette.dirty = true;
    }

    bool do_force = force || g_rt.palette.force_sync;
    if (!zvp_palette_should_apply_now(&g_rt.palette, now_ms, do_force)) {
        return 0;
    }

    int rc = 0;
    if (zvp_palette_is_neutral(&g_rt.palette)) {
        rc = zvp_lut_apply_palette_override(&g_rt.lut, NULL, true);
    } else {
        zvp_lut_slot_packet_t base_pkt;
        zvp_lut_slot_packet_t adj_pkt;
        zvp_lut_slot_packet_t comp_pkt;
        bool has_base = zvp_lut_get_base_slot_packet(&g_rt.lut, g_rt.lut.active_sel, &base_pkt);
        if (has_base) {
            zvp_lut_apply_adjust_ext_to_packet(&base_pkt,
                                               g_rt.lut.adjust[g_rt.lut.active_sel],
                                               &g_rt.lut.ext_adjust[g_rt.lut.active_sel],
                                               &adj_pkt);
        }
        zvp_palette_compose_packet(&g_rt.palette, has_base ? &adj_pkt : NULL, &comp_pkt);
        rc = zvp_lut_apply_palette_override(&g_rt.lut, &comp_pkt, true);
    }

    if (rc == 0) {
        g_rt.pal_last_base_sel = g_rt.lut.active_sel;
        zvp_palette_mark_applied(&g_rt.palette, now_ms);
    } else {
        /* 出错时推后下次节流重试窗口，并每 2s 打 1 条错误日志以便排错 */
        static uint64_t s_last_pal_err_ms = 0u;
        if (s_last_pal_err_ms == 0u || now_ms < s_last_pal_err_ms || (now_ms - s_last_pal_err_ms) >= 2000u) {
            s_last_pal_err_ms = now_ms;
            zvp_logf("[lut] pal_sync failed rc=%d sel=%u ovr=%d seq=%u apply_rc=%d",
                     rc, (unsigned)g_rt.lut.active_sel,
                     g_rt.lut.pal_override_active ? 1 : 0,
                     (unsigned)g_rt.lut.pal_override_seq,
                     g_rt.lut.last_apply_rc);
        }
        g_rt.palette.last_apply_ms = now_ms;
    }
    return rc;
}

static void rollback_state_on_gate_block(zvp_gate_status_t st,
                                         const zvp_wifi5g_platform_ops_t *wops)
{
    zvp_prefs_disk_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    int fd = open(ZVP_PREFS_PATH, O_RDONLY);
    bool has_cfg = false;
    ssize_t read_len = 0;
    if (fd >= 0) {
        read_len = read(fd, &cfg, sizeof(cfg));
        close(fd);
        has_cfg = prefs_is_valid_buf(&cfg, read_len);
    }

    int bk_rc = 0;
    if (has_cfg && (cfg.orig_saved || cfg.wifi5g_enabled)) {
        bk_rc = zvp_recovery_restore_backup_vals(
            wops, cfg.orig_saved != 0u,
            cfg.orig_nvram_go, cfg.orig_nvram_sta,
            cfg.orig_band_menu, cfg.orig_ap_ch_band);
        zvp_logf("门禁自恢复 WiFi Backup: wifi5g=%u orig_saved=%u rc=%d",
                 (unsigned)cfg.wifi5g_enabled, (unsigned)cfg.orig_saved, bk_rc);
    }
    if (has_cfg && cfg.version >= ZVP_PREFS_VERSION_V8 && cfg.zoom_bk_saved) {
        int zbk_rc = zvp_recovery_restore_zoom_backup_vals(
            wops, true, cfg.zoom_bk_orig);
        zvp_logf("门禁自恢复 Zoom Backup: w=%u t=%u rc=%d",
                 (unsigned)cfg.zoom_w_func, (unsigned)cfg.zoom_t_func, zbk_rc);
    }

    if (st == ZVP_GATE_DISABLED_NO_CARD) {
        /* 拔卡时仅把 NVRAM 修改相关开关置回原厂防止下次误写，保留其余配置 */
        bool need_rewrite = false;
        if (has_cfg && cfg.wifi5g_enabled != 0u) {
            cfg.wifi5g_enabled = 0u;
            need_rewrite = true;
        }
        if (has_cfg && cfg.version >= ZVP_PREFS_VERSION_V5 &&
            (cfg.zoom_w_func != (uint8_t)ZVP_ZOOM_FUNC_STOCK ||
             cfg.zoom_t_func != (uint8_t)ZVP_ZOOM_FUNC_STOCK)) {
            cfg.zoom_w_func = (uint8_t)ZVP_ZOOM_FUNC_STOCK;
            cfg.zoom_t_func = (uint8_t)ZVP_ZOOM_FUNC_STOCK;
            need_rewrite = true;
        }
        if (need_rewrite) {
            size_t wr_len = prefs_expected_size_for_version(cfg.version);
            if (wr_len > 0u) {
                (void)plat_bg_write_file(ZVP_PREFS_PATH, &cfg, wr_len);
            }
        }
    } else if (st == ZVP_GATE_DISABLED_KILL_FILE) {
        zvp_runtime_reset_prefs();
        (void)unlink(ZVP_CAL_CFG_PATH);
        (void)unlink(ZVP_LUT_CFG_PATH);
        (void)unlink(ZVP_LUT_BUNDLE_PATH);
    } else if (st == ZVP_GATE_DISABLED_UNINSTALL) {
        zvp_runtime_reset_prefs();
        (void)unlink(ZVP_CAL_CFG_PATH);
        (void)unlink(ZVP_LUT_CFG_PATH);
        (void)unlink(ZVP_LUT_BUNDLE_PATH);
        bool un_ok = zvp_boot_guard_disable_preload(
            &s_bg_ops, ZVP_MODE_DMODE_PATH, ZVP_MODE_PRELOAD_PATH);
        (void)unlink(ZVP_BOOT_GUARD_PATH);
        (void)unlink("/log/libzve10plugin.so");
        (void)unlink("/log/zvp_mtf.log");
        (void)unlink("/log/zvp_w0.log");
        zvp_logf("ZVP_UNINSTALL 一键卸载: ok=%d (已还原 dmode=3、preload 空及清除配置与插件本体)", un_ok ? 1 : 0);
    }
}

static bool is_playback_open_fast(void);
static bool is_native_ui_open_fast(void);

/* 仅在 UI 主线程执行非阻塞开机卡控门禁评估，严禁 usleep 卡死系统 */
static void ensure_boot_evaluated_ui_thread(uint64_t now)
{
    if (g_rt.boot_evaluated) {
        return;
    }
    if (g_rt.boot_start_ms == 0u) {
        g_rt.boot_start_ms = now;
    }

    zvp_wifi5g_platform_ops_t wops;
    zvp_gate_ops_t gops;
    zvp_bridge_init_platform(&wops, &gops);

    static uint64_t s_last_gate_poll_ms = 0u;
    if (s_last_gate_poll_ms != 0u && (now - s_last_gate_poll_ms) < 200u &&
        (now - g_rt.boot_start_ms) < 20000u) {
        return;
    }
    s_last_gate_poll_ms = now;

    zvp_gate_status_t st = zvp_gate_evaluate_boot(&gops, 0u, 0u);
    uint32_t cur_drives = gops.get_mount_drives ? gops.get_mount_drives() : 0u;
    if (st == ZVP_GATE_DISABLED_NO_CARD && (now - g_rt.boot_start_ms) < 20000u) {
        /* 实测 ZV-E10 Fsys 在开机约 11.5s 挂载 B: SD 卡，最多非阻塞等待 20s */
        return;
    }

    g_rt.boot_evaluated = true;
    g_rt.gate_status = st;

    if (st != ZVP_GATE_ALLOW) {
        g_rt.plugin_active = false;
        zvp_bridge_stop_ticker(&g_rt.bridge);
        rollback_state_on_gate_block(st, &wops);
        if (st != ZVP_GATE_DISABLED_UNINSTALL) {
            zvp_boot_guard_mark_healthy(&s_bg_ops, ZVP_BOOT_GUARD_PATH);
        }
        g_rt.guard_cleared = true;
        zvp_logf("卡控门禁拦截启动: %s drives=0x%x elapsed=%llums (保持纯原厂运行)",
                 zvp_gate_status_str(st), (unsigned)cur_drives,
                 (unsigned long long)(now - g_rt.boot_start_ms));
        return;
    }
    zvp_logf("卡控门禁放行: %s drives=0x%x elapsed=%llums",
             zvp_gate_status_str(st), (unsigned)cur_drives,
             (unsigned long long)(now - g_rt.boot_start_ms));

    if (access("/tmp/ZVP_PROBE", F_OK) == 0) {
        zvp_capture_probe_set_enabled(true);
    }

    /* 允许通过环境变量 ZVP_C1_KEY 覆盖默认 C1 键码以便探针/调试 */
    uint32_t c1_code = ZVP_KEY_C1_DEFAULT;
    const char *env_c1 = getenv("ZVP_C1_KEY");
    if (env_c1 && env_c1[0]) {
        uint32_t parsed = parse_u32_simple(env_c1);
        if (parsed != 0u) {
            c1_code = parsed;
        }
    }

    size_t mod_cnt = 0u;
    const zvp_module_t *const *mods = zvp_modules_get(&mod_cnt);
    for (size_t i = 0u; i < mod_cnt; ++i) {
        if (mods[i]->init) {
            (void)mods[i]->init(&g_rt, c1_code);
        }
    }
    zvp_bridge_cleanup_internal_drive_b();

    for (size_t i = 0u; i < mod_cnt; ++i) {
        if (mods[i]->boot_activate) {
            (void)mods[i]->boot_activate(&g_rt);
        }
    }
    g_rt.native_menu_touch_enabled = true;
    /* 回放对焦框默认开启：必须在 load_prefs_and_apply() 之前落默认值，
     * 否则没有配置文件（首次开机）时 g_rt 里是 0，会被 save_prefs 写回
     * 「关闭」，把功能永久关掉。 */
    g_rt.pb_focus_enabled = true;
    load_prefs_and_apply();
    (void)zvp_runtime_sync_zoom_backup();
    if (!zvp_palette_is_neutral(&g_rt.palette)) {
        (void)zvp_runtime_sync_palette(0u, true);
    }

    zvp_menu_touch_ops_t mops;
    if (zvp_bridge_init_menu_touch_ops(&mops) == 0) {
        zvp_menu_touch_cache_bases(mops.find_module_base);
        if (g_rt.native_menu_touch_enabled) {
            (void)zvp_menu_touch_init(&mops);
        }
    }
    zvp_menu_touch_set_enabled(g_rt.native_menu_touch_enabled);

    /* 回放对焦框：挂 libObj+0xe49750 只读 Hook，拿相机自己的显示旋转档位 */
    (void)zvp_pb_focus_install_hook();

    zvp_bridge_ensure_canvas(&g_rt.bridge);
    (void)is_playback_open_fast();
    (void)is_native_ui_open_fast();

    __sync_synchronize();
    g_rt.active_since_ms = now;
    g_rt.plugin_active = true;
    if (g_rt.mini_widget_enabled || g_rt.aspect.enabled) {
        zvp_ui_sync_overlay(&g_rt.ui);
    }
    zvp_logf("zve10plugin UI主线程激活成功: tid=%ld c1_key=0x%x canvas=%d sounds=%u",
             g_rt.ui_tid, (unsigned)c1_code, g_rt.bridge.canvas_ready ? 1 : 0,
             (unsigned)g_rt.sound.count);
}

#include <unistd.h>

__attribute__((constructor))
static void zvp_on_preload_init(void)
{
    memset(&g_rt, 0, sizeof(g_rt));
    g_rt.boot_start_ms = zvp_monotonic_ms();

    /* 仅允许注入相机主进程 im.elf，避免在 /etc/ld.so.preload 或子进程 fork/exec 场景下误触发门禁/看门狗 */
    char exe_path[256];
    ssize_t exe_len = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1u);
    if (exe_len <= 0) {
        g_rt.boot_tripped = true;
        g_rt.boot_evaluated = true;
        g_rt.guard_cleared = true;
        g_rt.plugin_active = false;
        return;
    }
    exe_path[(size_t)exe_len] = '\0';
    if (!zvp_is_target_im_exe_path(exe_path)) {
        g_rt.boot_tripped = true;
        g_rt.boot_evaluated = true;
        g_rt.guard_cleared = true;
        g_rt.plugin_active = false;
        return;
    }

    zvp_boot_guard_state_t bg;
    if (zvp_boot_guard_enter(&s_bg_ops,
                             ZVP_BOOT_GUARD_PATH,
                             ZVP_MODE_DMODE_PATH,
                             ZVP_MODE_PRELOAD_PATH,
                             ZVP_BOOT_GUARD_MAX_FAILS,
                             &bg)) {
        g_rt.boot_tripped = true;
        g_rt.boot_evaluated = true;
        g_rt.guard_cleared = true;
        g_rt.plugin_active = false;
        zvp_logf("开机看门狗自熔断触发: 连续异常>=%u次 (累计熔断=%u), 已自动还原mode3并清空preload",
                 (unsigned)ZVP_BOOT_GUARD_MAX_FAILS, (unsigned)bg.trip_count);
    }
}

__attribute__((destructor))
static void zvp_on_process_exit(void)
{
    __atomic_store_n(&g_rt.shutting_down, true, __ATOMIC_RELEASE);
    size_t mod_cnt = 0u;
    const zvp_module_t *const *mods = zvp_modules_get(&mod_cnt);
    for (size_t i = 0u; i < mod_cnt; ++i) {
        if (mods[i]->shutdown) {
            mods[i]->shutdown(&g_rt);
        }
    }
    if (!g_rt.boot_tripped && g_rt.boot_evaluated && !g_rt.guard_cleared) {
        zvp_boot_guard_mark_healthy(&s_bg_ops, ZVP_BOOT_GUARD_PATH);
        g_rt.guard_cleared = true;
    }
}

void zvp_runtime_handle_action_mask(uint32_t act_mask)
{
    if (!g_rt.plugin_active) {
        return;
    }
    bool quiescing = zvp_runtime_is_power_quiescing();
    if (quiescing && !(act_mask & (ZVP_ACT_CLOSE_MENU | ZVP_ACT_CLOSE_LUT_DRAWER))) {
        return;
    }
    if (act_mask & ZVP_ACT_CLOSE_LUT_DRAWER) {
        if (!quiescing) {
            zvp_logf("lut_drawer_close -> open=0");
            (void)zvp_lut_flush_pending_cfg(&g_rt.lut);
        }
        g_rt.lvgl.cur_touch_pressed = false;
        g_rt.tp_head = g_rt.tp_tail;
        if (g_rt.lvgl.initialized && g_rt.lvgl.indev_touch) {
            lv_indev_reset(g_rt.lvgl.indev_touch, NULL);
        }
        if (!(act_mask & (ZVP_ACT_TOGGLE_MENU | ZVP_ACT_CLOSE_MENU | ZVP_ACT_TOGGLE_PALETTE))) {
            zvp_ui_sync_overlay(&g_rt.ui);
        }
        if (quiescing) {
            return;
        }
    }
    if (act_mask & (ZVP_ACT_OPEN_LUT_DRAWER | ZVP_ACT_TOGGLE_LUT_DRAWER)) {
        if (g_rt.input.lut_drawer_open) {
            zvp_logf("lut_drawer_open -> open=1 (canvas_ready=%d)", g_rt.bridge.canvas_ready ? 1 : 0);
            if (g_rt.palette.enabled) {
                zvp_ui_toggle_palette(&g_rt.ui, "edge_drawer");
            }
            g_rt.last_lut_probe_ms = 0u;
            g_rt.lvgl.cur_touch_pressed = false;
            g_rt.tp_head = g_rt.tp_tail;
            if (g_rt.lvgl.initialized && g_rt.lvgl.indev_touch) {
                lv_indev_reset(g_rt.lvgl.indev_touch, NULL);
            }
            zvp_ui_sync_overlay(&g_rt.ui);
            if (g_rt.ui.built) {
                zvp_ui_overlay_lut_drawer_on_open(&g_rt.ui, &g_rt);
            }
        } else {
            zvp_logf("lut_drawer_toggle -> open=0");
            (void)zvp_lut_flush_pending_cfg(&g_rt.lut);
            g_rt.lvgl.cur_touch_pressed = false;
            g_rt.tp_head = g_rt.tp_tail;
            if (g_rt.lvgl.initialized && g_rt.lvgl.indev_touch) {
                lv_indev_reset(g_rt.lvgl.indev_touch, NULL);
            }
            zvp_ui_sync_overlay(&g_rt.ui);
        }
    }
    if (act_mask & ZVP_ACT_TOGGLE_MENU) {
        zvp_logf("menu_toggle -> visible=%d (canvas_ready=%d)",
                 g_rt.input.menu_visible ? 1 : 0,
                 g_rt.bridge.canvas_ready ? 1 : 0);
        if (!g_rt.input.menu_visible) {
            (void)zvp_lut_flush_pending_cfg(&g_rt.lut);
            (void)zvp_color_cal_flush_cfg(&g_rt.color_cal);
            g_rt.lvgl.cur_touch_pressed = false;
            g_rt.tp_head = g_rt.tp_tail;
        } else {
#if ZVP_FEAT_FILM_BRACKET
            /* 打开 C1 主菜单：立即退出胶片包围武装并恢复原滤镜（不等下一拍 tick） */
            if (zvp_fbrk_is_active(&g_rt.fbrk)) {
                (void)zvp_fbrk_cancel(&g_rt.fbrk, ZVP_FBRK_ERR_MENU_OPEN);
            }
#endif
            (void)zvp_color_cal_sync_external_bright(&g_rt.color_cal, zvp_monotonic_ms());
            g_rt.last_lut_probe_ms = 0u;
        }
        zvp_ui_set_visible(&g_rt.ui, g_rt.input.menu_visible);
    } else if (act_mask & ZVP_ACT_CLOSE_MENU) {
        if (!quiescing) {
            zvp_logf("menu_close -> visible=0");
            (void)zvp_lut_flush_pending_cfg(&g_rt.lut);
            (void)zvp_color_cal_flush_cfg(&g_rt.color_cal);
        }
        g_rt.lvgl.cur_touch_pressed = false;
        g_rt.tp_head = g_rt.tp_tail;
        zvp_ui_set_visible(&g_rt.ui, false);
        if (quiescing) {
            return;
        }
    }

    if (act_mask & ZVP_ACT_TOGGLE_PALETTE) {
        if (g_rt.input.menu_visible && !g_rt.palette.enabled) {
            g_rt.input.menu_visible = false;
            (void)zvp_lut_flush_pending_cfg(&g_rt.lut);
            (void)zvp_color_cal_flush_cfg(&g_rt.color_cal);
            zvp_ui_set_visible(&g_rt.ui, false);
        }
        zvp_ui_toggle_palette(&g_rt.ui, "fn_long");
    }

#if ZVP_FEAT_SAFETY_SHUTTER
    if (act_mask & ZVP_ACT_CYCLE_SAFETY_SHUTTER) {
        int s_rc = zvp_safety_cycle_preset(&g_rt.safety);
        zvp_runtime_save_prefs();
        g_rt.safety_toast_until_ms = zvp_monotonic_ms() + 1800u;
        zvp_logf("[safety] cycle -> preset=%u still=%u/%us rc=%d msg=%s",
                 (unsigned)g_rt.safety.preset,
                 (unsigned)g_rt.safety.eff_still_numer,
                 (unsigned)g_rt.safety.eff_still_denom,
                 s_rc, g_rt.safety.status_msg);
        if (g_rt.ui.built) {
            zvp_ui_refresh(&g_rt.ui);
            zvp_ui_show_safety_toast(&g_rt.ui, &g_rt);
            zvp_ui_sync_overlay(&g_rt.ui);
        } else {
            zvp_ui_sync_overlay(&g_rt.ui);
        }
    }
#endif

    if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_NAV_DOWN |
                    ZVP_ACT_NAV_LEFT | ZVP_ACT_NAV_RIGHT | ZVP_ACT_NAV_ENTER |
                    ZVP_ACT_DIAL_NEXT | ZVP_ACT_DIAL_PREV)) {
        if (!zvp_ui_handle_nav_key(&g_rt.ui, act_mask)) {
            if (act_mask & ZVP_ACT_NAV_UP)    zvp_lvgl_port_push_key(&g_rt.lvgl, LV_KEY_PREV);
            if (act_mask & ZVP_ACT_NAV_DOWN)  zvp_lvgl_port_push_key(&g_rt.lvgl, LV_KEY_NEXT);
            if (act_mask & ZVP_ACT_NAV_LEFT)  zvp_lvgl_port_push_key(&g_rt.lvgl, LV_KEY_LEFT);
            if (act_mask & ZVP_ACT_NAV_RIGHT) zvp_lvgl_port_push_key(&g_rt.lvgl, LV_KEY_RIGHT);
            if (act_mask & ZVP_ACT_NAV_ENTER) zvp_lvgl_port_push_key(&g_rt.lvgl, LV_KEY_ENTER);
        }
    }
}

static bool read_str_ref_clock_ms(int64_t *out_ms, bool *out_is_boottime)
{
    if (!out_ms) {
        return false;
    }
#if defined(__arm__) && defined(SYS_clock_gettime)
    int32_t ts[2] = { 0, 0 }; /* 32-bit ARM EABI struct timespec，规避 __clock_gettime64@GLIBC_2.34 */
    if (syscall(SYS_clock_gettime, 7 /* CLOCK_BOOTTIME */, ts) == 0) {
        *out_ms = (int64_t)(uint32_t)ts[0] * 1000LL + (int64_t)(uint32_t)ts[1] / 1000000LL;
        if (out_is_boottime) *out_is_boottime = true;
        return true;
    }
    if (syscall(SYS_clock_gettime, 0 /* CLOCK_REALTIME */, ts) == 0) {
        *out_ms = (int64_t)(uint32_t)ts[0] * 1000LL + (int64_t)(uint32_t)ts[1] / 1000000LL;
        if (out_is_boottime) *out_is_boottime = false;
        return true;
    }
#else
    (void)out_is_boottime;
#endif
    return false;
}

static void arm_sound_resume(uint64_t due_ms, uint32_t reason_bit, bool urgent)
{
    if (!g_rt.sound_resume_armed || due_ms > g_rt.sound_resume_due_ms) {
        g_rt.sound_resume_due_ms = due_ms;
    }
    g_rt.sound_resume_reason_mask |= reason_bit;
    if (urgent) {
        g_rt.sound_resume_urgent = true;
    }
    g_rt.sound_resume_armed = true;
}

static void format_resume_reasons(uint32_t mask, char *buf, size_t cap)
{
    if (!buf || cap == 0u) return;
    buf[0] = '\0';
    static const struct { uint32_t bit; const char *name; } k_tags[] = {
        { 0x01u, "audio_pin" },
        { 0x02u, "audio_res" },
        { 0x04u, "mem_pipe" },
        { 0x08u, "power_key" },
        { 0x10u, "boottime" },
        { 0x20u, "wall_clk" },
        { 0x40u, "ui_gap" },
        { 0x80u, "bin_miss" },
    };
    size_t pos = 0u;
    for (size_t i = 0u; i < sizeof(k_tags) / sizeof(k_tags[0]); i++) {
        if (mask & k_tags[i].bit) {
            pos += (size_t)snprintf(buf + pos, cap - pos, "%s%s", pos ? "+" : "", k_tags[i].name);
            if (pos + 1u >= cap) break;
        }
    }
    if (pos == 0u) {
        snprintf(buf, cap, "none");
    }
}

static void trigger_visual_resume(const char *reason)
{
    size_t mod_cnt = 0u;
    const zvp_module_t *const *mods = zvp_modules_get(&mod_cnt);
    for (size_t i = 0u; i < mod_cnt; ++i) {
        if (mods[i]->on_resume) {
            mods[i]->on_resume(&g_rt, reason);
        }
    }
}

static void process_sound_resume_if_needed(uint64_t now)
{
    uint32_t pwr_seq = __atomic_load_n(&g_rt.power_resume_seq, __ATOMIC_ACQUIRE);
    if (pwr_seq != g_rt.handled_power_resume_seq) {
        g_rt.handled_power_resume_seq = pwr_seq;
        trigger_visual_resume("power_key");
        if (g_rt.shutter_sound_enabled || g_rt.sound.prepared) {
            uint64_t pwr_ms = __atomic_load_n(&g_rt.power_resume_ms, __ATOMIC_ACQUIRE);
            uint64_t base = (pwr_ms > now) ? pwr_ms : now;
            arm_sound_resume(base + 1200u, 0x08u, false);
        }
    }

    uint32_t snd_seq = zvp_sound_hook_get_resume_seq();
    if (snd_seq != g_rt.handled_audio_resume_seq) {
        g_rt.handled_audio_resume_seq = snd_seq;
        uint32_t hook_reasons = zvp_sound_hook_take_resume_reasons() & 0x07u;
        if (hook_reasons == 0u) hook_reasons = 0x02u;
        if (g_rt.shutter_sound_enabled || g_rt.sound.prepared) {
            arm_sound_resume(now + 1200u, hook_reasons, false);
        }
    }

    if (g_rt.last_resume_check_ms == 0u || (now - g_rt.last_resume_check_ms) >= 500u) {
        uint64_t gap = (g_rt.last_resume_check_ms > 0u && now > g_rt.last_resume_check_ms)
                           ? (now - g_rt.last_resume_check_ms) : 0u;
        g_rt.last_resume_check_ms = now;

        int64_t ref_ms = 0;
        bool is_boot = false;
        if (read_str_ref_clock_ms(&ref_ms, &is_boot)) {
            int64_t diff_ms = ref_ms - (int64_t)now;
            if (g_rt.has_wall_mono_diff && g_rt.wall_mono_is_boottime == is_boot) {
                int64_t delta = diff_ms - g_rt.last_wall_mono_diff_ms;
                if (delta < 0) delta = -delta;
                if (delta > 1500LL || gap > 3000u) {
                    const char *rtag = (delta > 1500LL) ? (is_boot ? "boottime" : "wall_clk") : "ui_gap";
                    trigger_visual_resume(rtag);
                    if (g_rt.shutter_sound_enabled || g_rt.sound.prepared) {
                        uint32_t rbit = (delta > 1500LL) ? (is_boot ? 0x10u : 0x20u) : 0x40u;
                        arm_sound_resume(now + 1200u, rbit, false);
                    }
                }
            }
            g_rt.last_wall_mono_diff_ms = diff_ms;
            g_rt.wall_mono_is_boottime = is_boot;
            g_rt.has_wall_mono_diff = true;
        } else if (gap > 3000u) {
            trigger_visual_resume("ui_gap");
            if (g_rt.shutter_sound_enabled || g_rt.sound.prepared) {
                arm_sound_resume(now + 1200u, 0x40u, false);
            }
        }

        if (g_rt.shutter_sound_enabled && g_rt.sound.prepared) {
            static uint64_t s_last_bin_check_ms = 0u;
            if (s_last_bin_check_ms == 0u || now < s_last_bin_check_ms || (now - s_last_bin_check_ms) >= 2500u) {
                s_last_bin_check_ms = now;
                const char *bin_path = g_rt.sound.active_bin_path[0]
                                           ? g_rt.sound.active_bin_path
                                           : ZVP_SOUND_ACTIVE_BIN_PATH;
                if (access(bin_path, F_OK) != 0) {
                    arm_sound_resume(now, 0x80u, true);
                }
            }
        }
    }

    /* 仅在启动门禁通过且 UI 通道就绪后执行，且非 bin_missing 场景强制 >=5000ms 去抖 */
    if (g_rt.sound_resume_armed &&
        g_rt.boot_evaluated && g_rt.bridge.canvas_ready &&
        now >= g_rt.sound_resume_due_ms) {
        if (!g_rt.sound_resume_urgent &&
            g_rt.last_sound_resume_exec_ms != 0u &&
            (now - g_rt.last_sound_resume_exec_ms) < 5000u) {
            g_rt.sound_resume_armed = false;
            g_rt.sound_resume_reason_mask = 0u;
            return;
        }
        uint32_t rmask = g_rt.sound_resume_reason_mask;
        g_rt.sound_resume_armed = false;
        g_rt.sound_resume_urgent = false;
        g_rt.sound_resume_reason_mask = 0u;
        if (g_rt.shutter_sound_enabled || g_rt.sound.prepared) {
            char rbuf[64];
            format_resume_reasons(rmask, rbuf, sizeof(rbuf));
            g_rt.last_sound_resume_exec_ms = now;
            zvp_sound_invalidate_for_resume(&g_rt.sound, g_rt.shutter_sound_enabled, rbuf);
            g_rt.handled_audio_resume_seq = zvp_sound_hook_get_resume_seq();
            (void)zvp_sound_hook_take_resume_reasons();
        }
    }
}

static void runtime_on_animate_at(uint64_t now)
{
    if (!g_rt.plugin_active) {
        return;
    }

    /* 0. 处理电源开关/息屏唤醒后的视觉管道恢复与自定义快门音热重载 */
    process_sound_resume_if_needed(now);

    /* 排空静态拍照管线只读测绘探针日志 */
    zvp_capture_probe_drain_logs();

    /* 0. 在 UI 主线程安全打印左缘触控/门禁诊断日志（限前 30 条左/右缘 DOWN 或 OPEN_LUT_DRAWER） */
    static uint32_t s_ed_logs = 0u;
    while (g_rt.ed_head != g_rt.ed_tail) {
        uint32_t h = g_rt.ed_head;
        zvp_edge_diag_sample_t ed = g_rt.edge_diag_queue[h];
        __sync_synchronize();
        g_rt.ed_head = (h + 1u) % ZVP_EDGE_DIAG_QUEUE_SIZE;
        s_ed_logs++;
        zvp_logf("edge_tp #%u: raw=(%d,%d) ui=(%d,%d) rot180=%u edge_en=%u menu=%u drw=%u pal=%u pb=%u native_ui=%u watch=%u tact=0x%x",
                 (unsigned)s_ed_logs,
                 (int)ed.raw_x, (int)ed.raw_y, (int)ed.ui_x, (int)ed.ui_y,
                 (unsigned)ed.rot180, (unsigned)ed.edge_en, (unsigned)ed.menu,
                 (unsigned)ed.drw, (unsigned)ed.pal, (unsigned)ed.pb,
                 (unsigned)ed.native_ui, (unsigned)ed.watch, (unsigned)ed.tact);
    }

    /* 0. 在 UI 主线程安全打印菜单开启期按键诊断码（限前 256 条，屏蔽陀螺仪/姿态传感器刷屏） */
    static uint32_t s_kl_logs = 0;
    while (g_rt.kl_head != g_rt.kl_tail) {
        uint32_t h = g_rt.kl_head;
        zvp_keylog_sample_t ks = g_rt.keylog_queue[h];
        __sync_synchronize();
        g_rt.kl_head = (h + 1u) % ZVP_KEYLOG_QUEUE_SIZE;
        if ((ks.w0 & 0xFFFF8000u) == 0x15078000u) {
            continue;
        }
        g_rt.diag_last_key_w0 = ks.w0;
        bool is_std_rel = (ks.w2 == 0u) &&
            (ks.w0 == ZVP_KEY_UP || ks.w0 == ZVP_KEY_DOWN ||
             ks.w0 == ZVP_KEY_LEFT || ks.w0 == ZVP_KEY_RIGHT ||
             ks.w0 == ZVP_KEY_MENU || ks.w0 == ZVP_KEY_C1_DEFAULT ||
             ks.w0 == ZVP_KEY_C1_DEFOCUS_AUX);
        if (s_kl_logs < 256u && !is_std_rel) {
            s_kl_logs++;
            zvp_logf("menu_key #%u: w0=0x%08x w2=0x%08x consumed=%d",
                     (unsigned)s_kl_logs, (unsigned)ks.w0, (unsigned)ks.w2, ks.consumed ? 1 : 0);
        }
    }

    /* 0. 在处理触控和按键之前先推进 LVGL 毫秒时基，确保 lv_indev_read 看到准确的帧时间 */
    if (g_rt.lvgl.initialized) {
        zvp_lvgl_port_advance_tick(&g_rt.lvgl, (uint32_t)now);
    }

    /* 1. 排空输入线程 SPSC 按键动作队列 */
    bool had_key_nav = false;
    while (g_rt.q_head != g_rt.q_tail) {
        uint32_t h = g_rt.q_head;
        uint32_t act = g_rt.act_queue[h];
        __sync_synchronize();
        g_rt.q_head = (h + 1u) % ZVP_ACT_QUEUE_SIZE;

        if (act & (ZVP_ACT_NAV_UP | ZVP_ACT_NAV_DOWN | ZVP_ACT_NAV_LEFT |
                   ZVP_ACT_NAV_RIGHT | ZVP_ACT_NAV_ENTER |
                   ZVP_ACT_DIAL_NEXT | ZVP_ACT_DIAL_PREV |
                   ZVP_ACT_TOGGLE_MENU | ZVP_ACT_CLOSE_MENU |
                   ZVP_ACT_TOGGLE_LUT_DRAWER | ZVP_ACT_OPEN_LUT_DRAWER | ZVP_ACT_CLOSE_LUT_DRAWER |
                   ZVP_ACT_TOGGLE_PALETTE | ZVP_ACT_CYCLE_SAFETY_SHUTTER)) {
            had_key_nav = true;
        }
        zvp_runtime_handle_action_mask(act);
    }

    /* 2. 使用事件驱动模式 (LV_INDEV_MODE_EVENT) 直读触控样本：
     *    严格保留每一处 PRESS / RELEASE 状态边沿，并对同帧内连续 MOVE 样本合并到最新坐标 */
    bool drained_touch = false;
    static uint32_t s_tp_ui_logs = 0;
    static bool s_prev_tp_log_down = false;
    static bool s_prev_indev_down = false;
    while (g_rt.tp_head != g_rt.tp_tail) {
        uint32_t h = g_rt.tp_head;
        zvp_touch_sample_t smp = g_rt.touch_queue[h];
        __sync_synchronize();
        g_rt.tp_head = (h + 1u) % ZVP_TOUCH_QUEUE_SIZE;

        g_rt.diag_last_tp_x = smp.x;
        g_rt.diag_last_tp_y = smp.y;
        if (s_tp_ui_logs < 120u && (smp.pressed != s_prev_tp_log_down)) {
            s_tp_ui_logs++;
            zvp_logf("tp ui #%u: raw=(%d,%d) ui=(%d,%d) down=%d",
                     (unsigned)s_tp_ui_logs, (int)smp.raw_x, (int)smp.raw_y,
                     (int)smp.x, (int)smp.y, smp.pressed ? 1 : 0);
        }
        s_prev_tp_log_down = smp.pressed;

        if (smp.pressed && s_prev_indev_down &&
            g_rt.tp_head != g_rt.tp_tail &&
            g_rt.touch_queue[g_rt.tp_head].pressed) {
            if (g_rt.palette.dragging) {
                g_rt.ui.pal_drag_tp_cnt++;
            }
            continue;
        }
        s_prev_indev_down = smp.pressed;

        g_rt.lvgl.cur_touch_x = smp.x;
        g_rt.lvgl.cur_touch_y = smp.y;
        g_rt.lvgl.cur_touch_pressed = smp.pressed;
        if (zvp_input_has_active_overlay(&g_rt.input) &&
            g_rt.lvgl.initialized && g_rt.lvgl.indev_touch) {
            if (g_rt.palette.dragging) {
                g_rt.ui.pal_drag_tp_cnt++;
            }
            lv_indev_read(g_rt.lvgl.indev_touch);
            drained_touch = true;
        }
    }
    g_rt.touch_dirty = false;

    bool flip_pending = false;
    if (g_rt.flip_dirty) {
        g_rt.flip_dirty = false;
        flip_pending = true;
    }

    bool aspect_need_sync = false;
    if (g_rt.aspect_hw_dirty) {
        g_rt.aspect_hw_dirty = false;
        if (g_rt.pending_vdf_valid) {
            int16_t vx = g_rt.pending_vdf_x;
            int16_t vy = g_rt.pending_vdf_y;
            int16_t vw = g_rt.pending_vdf_w;
            int16_t vh = g_rt.pending_vdf_h;
            if (!g_rt.aspect.hw.vdf_rect_valid ||
                g_rt.aspect.hw.vdf_rect.x != vx || g_rt.aspect.hw.vdf_rect.y != vy ||
                g_rt.aspect.hw.vdf_rect.w != vw || g_rt.aspect.hw.vdf_rect.h != vh) {
                zvp_aspect_update_vdf_rect(&g_rt.aspect, vx, vy, vw, vh);
                aspect_need_sync = true;
            }
        }
        if (g_rt.pending_panel_valid) {
            uint8_t r0 = g_rt.pending_panel_raw[0];
            uint8_t r1 = g_rt.pending_panel_raw[1];
            bool p16 = (r1 == 2u);
            if (!g_rt.aspect.hw.panel_aspect_valid ||
                g_rt.aspect.hw.vdf_panel_raw[0] != r0 ||
                g_rt.aspect.hw.vdf_panel_raw[1] != r1) {
                zvp_aspect_update_panel_aspect(&g_rt.aspect, p16, r0, r1);
                aspect_need_sync = true;
            }
        }
    }

    static uint64_t s_last_view_poll_ms = 0u;
    if (g_rt.aspect.enabled &&
        (s_last_view_poll_ms == 0u || (now - s_last_view_poll_ms) >= 80u)) {
        s_last_view_poll_ms = now;
        extern void zvp_aspect_poll_native_view_state(bool *out_changed);
        bool view_changed = false;
        zvp_aspect_poll_native_view_state(&view_changed);
        if (view_changed) {
            aspect_need_sync = true;
        }
    }

    if (flip_pending) {
        aspect_need_sync = true;
    }

    /* 回放对焦框：轮询回放状态，解析当前显示 JPEG 的 Sony MakerNote 对焦点 */
    if (zvp_pb_focus_tick(now)) {
        zvp_ui_sync_overlay(&g_rt.ui);
    }

    if (aspect_need_sync) {
        zvp_aspect_recompute(&g_rt.aspect, zvp_input_is_ui_rotated_180(&g_rt.input));
        static uint32_t s_asp_sync_logs = 0u;
        if (s_asp_sync_logs < 32u) {
            s_asp_sync_logs++;
            uint32_t p_push = 0u, p_drain = 0u, p_dl = 0u, p_dh = 0u, p_df = 0u;
            int p_lk = 0;
            zvp_capture_probe_get_stats(&p_push, &p_drain, &p_dl, &p_dh, &p_df, &p_lk);
            zvp_logf("aspect sync #%u: en=%d view=(%d,%d,%d,%d) frame=(%d,%d,%d,%d) menu=%d pb=%d probe=(%u/%u dl=%u dh=%u df=%u lk=%d)",
                     (unsigned)s_asp_sync_logs, g_rt.aspect.enabled ? 1 : 0,
                     (int)g_rt.aspect.layout.view_rect.x, (int)g_rt.aspect.layout.view_rect.y,
                     (int)g_rt.aspect.layout.view_rect.w, (int)g_rt.aspect.layout.view_rect.h,
                     (int)g_rt.aspect.layout.frame_rect.x, (int)g_rt.aspect.layout.frame_rect.y,
                     (int)g_rt.aspect.layout.frame_rect.w, (int)g_rt.aspect.layout.frame_rect.h,
                     g_rt.aspect.hw.camera_in_menu ? 1 : 0,
                     g_rt.aspect.hw.camera_in_playback ? 1 : 0,
                     (unsigned)p_push, (unsigned)p_drain,
                     (unsigned)p_dl, (unsigned)p_dh, (unsigned)p_df, p_lk);
        }
        if (g_rt.aspect.enabled || g_rt.ui.built) {
            zvp_ui_sync_overlay(&g_rt.ui);
        }
    }

    /* 3. 处理长按阈值定时器与各注册模块后台轮询 */
    if (!g_rt.guard_cleared && g_rt.active_since_ms != 0u &&
        now >= g_rt.active_since_ms &&
        (now - g_rt.active_since_ms) >= ZVP_BOOT_GUARD_HEALTHY_MS) {
        zvp_boot_guard_mark_healthy(&s_bg_ops, ZVP_BOOT_GUARD_PATH);
        g_rt.guard_cleared = true;
        zvp_logf("开机看门狗已解除: 插件已稳定运行 %llums",
                 (unsigned long long)(now - g_rt.active_since_ms));
    }

    uint32_t tick_act = zvp_input_tick(&g_rt.input, now);
    if (tick_act != ZVP_ACT_NONE) {
        had_key_nav = true;
        zvp_runtime_handle_action_mask(tick_act);
    }

    bool mod_ui_refresh = false;
    bool mod_overlay_sync = false;
    size_t mod_cnt = 0u;
    const zvp_module_t *const *mods = zvp_modules_get(&mod_cnt);
    for (size_t i = 0u; i < mod_cnt; ++i) {
        if (mods[i]->tick) {
            mods[i]->tick(&g_rt, now, &mod_ui_refresh, &mod_overlay_sync);
        }
    }
    if (mod_ui_refresh && g_rt.ui.built) {
        zvp_ui_refresh(&g_rt.ui);
    }
    if (mod_overlay_sync) {
        zvp_ui_sync_overlay(&g_rt.ui);
    }

    if (flip_pending && g_rt.ui.built) {
        zvp_ui_refresh(&g_rt.ui);
        if ((zvp_input_has_active_overlay(&g_rt.input) ||
             zvp_aspect_should_display(&g_rt.aspect, g_rt.input.menu_visible)) &&
            g_rt.ui.scr) {
            lv_obj_invalidate(g_rt.ui.scr);
        }
    }

    /* 4. 仅在 UI 主线程执行 LVGL 刷新与 Sprite 提交（菜单 / 悬浮窗 / 纵横比遮罩） */
#if ZVP_FEAT_SAFETY_SHUTTER
    bool safety_toast_active = (!g_rt.input.menu_visible && g_rt.safety_toast_until_ms != 0u);
#else
    bool safety_toast_active = false;
#endif
    bool overlay_active = zvp_input_has_active_overlay(&g_rt.input) || safety_toast_active ||
                          zvp_pb_focus_is_active();
    bool aspect_active = zvp_aspect_should_display(&g_rt.aspect, g_rt.input.menu_visible);
    if ((overlay_active || aspect_active) && g_rt.lvgl.initialized) {
        static uint64_t s_last_static_lvgl_ms = 0u;
        bool run_lvgl = overlay_active || aspect_need_sync || flip_pending || drained_touch || had_key_nav ||
                        (s_last_static_lvgl_ms == 0u || (now - s_last_static_lvgl_ms) >= 100u);
        if (run_lvgl) {
            if (!overlay_active) {
                s_last_static_lvgl_ms = now;
            }
            uint64_t lv_t0 = g_rt.palette.dragging ? zvp_monotonic_ms() : 0u;
            zvp_lvgl_port_render(&g_rt.lvgl);
            if ((drained_touch || had_key_nav) && g_rt.lvgl.disp) {
                /* 触摸/按键改变界面后当帧立即同步提交，不等待定时器对齐 */
                lv_refr_now(g_rt.lvgl.disp);
            }
            if (g_rt.palette.dragging) {
                uint32_t lv_dt = (uint32_t)(zvp_monotonic_ms() - lv_t0);
                if (lv_dt > g_rt.ui.pal_drag_max_lvgl_ms) {
                    g_rt.ui.pal_drag_max_lvgl_ms = lv_dt;
                }
            }
        }
    }
}

void zvp_runtime_on_animate(void)
{
    runtime_on_animate_at(zvp_monotonic_ms());
}

static bool runtime_needs_fast_tick(const zvp_runtime_t *rt, uint64_t now)
{
    if (!rt) {
        return false;
    }
    if (!rt->guard_cleared) {
        return true;
    }
    size_t mod_cnt = 0u;
    const zvp_module_t *const *mods = zvp_modules_get(&mod_cnt);
    for (size_t i = 0u; i < mod_cnt; ++i) {
        if (mods[i]->needs_fast_tick && mods[i]->needs_fast_tick(rt, now)) {
            return true;
        }
    }
    return false;
}

void zvp_runtime_ui_frame_tick(void)
{
    if (__atomic_load_n(&g_rt.shutting_down, __ATOMIC_ACQUIRE) || should_bypass_all()) {
        return;
    }

    long tid = zvp_gettid();
    if (g_rt.ui_tid == 0) {
        g_rt.ui_tid = tid;
    } else if (tid != g_rt.ui_tid) {
        return;
    }

    if (__atomic_load_n(&g_rt.power_off_seen, __ATOMIC_ACQUIRE)) {
        /* 关机瞬态静默：通知注册模块、降回默认 30Hz 节奏并冻结轮询与日志 */
        size_t mod_cnt = 0u;
        const zvp_module_t *const *mods = zvp_modules_get(&mod_cnt);
        for (size_t i = 0u; i < mod_cnt; ++i) {
            if (mods[i]->on_power_quiesce) {
                mods[i]->on_power_quiesce(&g_rt);
            }
        }
        if (g_rt.bridge.ws_fast_active) {
            zvp_bridge_set_fast_cadence(&g_rt.bridge, false);
        }
        return;
    }

    static volatile int s_in_anim = 0;
    if (s_in_anim != 0) {
        return;
    }
    s_in_anim = 1;

    uint64_t now = zvp_monotonic_ms();
    /* 稳态（开机看门狗解除后）一次性统计 Sony WidgetBase::onAnimate 原生回调真实周期 */
    if (g_rt.plugin_active && g_rt.guard_cleared) {
        static uint64_t s_raw_prev_ms = 0u;
        static uint32_t s_raw_cnt = 0u;
        static uint64_t s_raw_sum = 0u;
        static uint32_t s_raw_min = 0xFFFFFFFFu;
        static uint32_t s_raw_max = 0u;
        static uint32_t s_b0 = 0u, s_b16 = 0u, s_b33 = 0u, s_b50 = 0u;
        if (s_raw_cnt < 64u) {
            if (s_raw_prev_ms != 0u && now >= s_raw_prev_ms) {
                uint32_t dt = (uint32_t)(now - s_raw_prev_ms);
                s_raw_sum += dt;
                if (dt < s_raw_min) s_raw_min = dt;
                if (dt > s_raw_max) s_raw_max = dt;
                if (dt <= 5u) s_b0++;
                else if (dt <= 22u) s_b16++;
                else if (dt <= 42u) s_b33++;
                else s_b50++;
                s_raw_cnt++;
                if (s_raw_cnt == 64u) {
                    zvp_logf("[perf] steady onAnimate (n=64): avg=%u.%ums min=%ums max=%ums hist(<=5:%u 6-22:%u 23-42:%u >42:%u)",
                             (unsigned)(s_raw_sum / 64u),
                             (unsigned)(((s_raw_sum % 64u) * 10u) / 64u),
                             (unsigned)s_raw_min, (unsigned)s_raw_max,
                             (unsigned)s_b0, (unsigned)s_b16, (unsigned)s_b33, (unsigned)s_b50);
                }
            }
            s_raw_prev_ms = now;
        }
    }
    ensure_boot_evaluated_ui_thread(now);

    if (g_rt.plugin_active) {
        if (!g_rt.bridge.canvas_ready && !g_rt.bridge.canvas_failed) {
            zvp_bridge_ensure_canvas(&g_rt.bridge);
        }

        bool want_60hz = zvp_input_has_active_overlay(&g_rt.input) ||
#if ZVP_FEAT_FOCUS_BRACKET
                         zvp_fb_is_running(&g_rt.fb) ||
#endif
#if ZVP_FEAT_FILM_BRACKET
                         zvp_fbrk_is_active(&g_rt.fbrk) ||
#endif
                         g_rt.input.c1_is_down || g_rt.input.fn_is_down;
        zvp_bridge_set_fast_cadence(&g_rt.bridge, want_60hz);
        if (g_rt.bridge.ws_fast_active) {
            static uint64_t s_f_prev_ms = 0u;
            static uint32_t s_f_cnt = 0u;
            static uint64_t s_f_sum = 0u;
            static uint32_t s_f_min = 0xFFFFFFFFu;
            static uint32_t s_f_max = 0u;
            static uint32_t s_fb0 = 0u, s_fb16 = 0u, s_fb33 = 0u, s_fb50 = 0u;
            if (s_f_cnt < 64u) {
                if (s_f_prev_ms != 0u && now >= s_f_prev_ms) {
                    uint32_t fdt = (uint32_t)(now - s_f_prev_ms);
                    s_f_sum += fdt;
                    if (fdt < s_f_min) s_f_min = fdt;
                    if (fdt > s_f_max) s_f_max = fdt;
                    if (fdt <= 5u) s_fb0++;
                    else if (fdt <= 22u) s_fb16++;
                    else if (fdt <= 42u) s_fb33++;
                    else s_fb50++;
                    s_f_cnt++;
                    if (s_f_cnt == 64u) {
                        zvp_logf("[perf] fast 60Hz onAnimate (n=64): avg=%u.%ums min=%ums max=%ums hist(<=5:%u 6-22:%u 23-42:%u >42:%u)",
                                 (unsigned)(s_f_sum / 64u),
                                 (unsigned)(((s_f_sum % 64u) * 10u) / 64u),
                                 (unsigned)s_f_min, (unsigned)s_f_max,
                                 (unsigned)s_fb0, (unsigned)s_fb16, (unsigned)s_fb33, (unsigned)s_fb50);
                    }
                }
                s_f_prev_ms = now;
            }
        }

        bool has_pending = (g_rt.q_head != g_rt.q_tail) ||
                           (g_rt.tp_head != g_rt.tp_tail) ||
                           g_rt.touch_dirty || g_rt.flip_dirty;
        /* 使用 12ms 门槛容纳 ~16.6ms VSYNC 轻微调度抖动，防止偶发 15ms 被延迟到下一跳 (~33ms) */
        uint64_t tick_interval = (has_pending || runtime_needs_fast_tick(&g_rt, now)) ? 12u : 100u;
        if (has_pending || g_rt.last_anim_ms == 0u || (now - g_rt.last_anim_ms) >= tick_interval) {
            g_rt.last_anim_ms = now;
            g_rt.bridge.anim_ticks++;
            runtime_on_animate_at(now);
        }
    }

    s_in_anim = 0;
}

static void ui_thread_bootstrap_if_needed(void)
{
    if (zvp_runtime_is_power_quiescing() || should_bypass_all()) {
        return;
    }
    if (g_rt.bridge.ticker_ready || g_rt.bridge.ticker_failed) {
        return;
    }

    static volatile int s_in_boot = 0;
    if (!__sync_bool_compare_and_swap(&s_in_boot, 0, 1)) {
        return;
    }

    if (!g_rt.bridge.ticker_ready && !g_rt.bridge.ticker_failed) {
        zvp_bridge_ensure_ticker(&g_rt.bridge);
    }

    __sync_synchronize();
    s_in_boot = 0;
}

/* ============================================================================
 * Sony UI 主线程哨兵钩子 + 输入/createEvent 总闸阻断钩子
 * ========================================================================== */

typedef void  (*fn_widget_set_mode_t)(void *self, int mode);
typedef void  (*fn_set_disp_state_t)(void *self, bool disp);
typedef int   (*fn_snd_event_t)(zvp_infra_input_event_t *ev);
typedef int   (*fn_cb_panel_t)(int dev, zvp_infra_input_event_t *ev);
typedef int   (*fn_cb_tp_t)(int dev, zvp_infra_input_event_t *ev);
typedef void *(*fn_create_event_t)(void *self, unsigned long ev_id, unsigned char flag);
typedef void  (*fn_set_flip_t)(void *self, bool flip, bool b2);
typedef void  (*fn_set_r180_t)(void *self, bool r180);

void _ZN2ux6wgtsys6Widget7setModeENS0_10WidgetModeE(void *self, int mode)
{
    static fn_widget_set_mode_t real_fn = NULL;
    if (!real_fn) {
        real_fn = (fn_widget_set_mode_t)dlsym(RTLD_NEXT, "_ZN2ux6wgtsys6Widget7setModeENS0_10WidgetModeE");
    }
    if (real_fn) {
        real_fn(self, mode);
    }
    ui_thread_bootstrap_if_needed();
}

void _ZN2ux6wgtsys6Widget7setModeENS1_10WidgetModeE(void *self, int mode)
{
    static fn_widget_set_mode_t real_fn = NULL;
    if (!real_fn) {
        real_fn = (fn_widget_set_mode_t)dlsym(RTLD_NEXT, "_ZN2ux6wgtsys6Widget7setModeENS1_10WidgetModeE");
    }
    if (real_fn) {
        real_fn(self, mode);
    }
    ui_thread_bootstrap_if_needed();
}

void _ZN20LayoutableWidgetBase12setDispStateEb(void *self, bool disp)
{
    static fn_set_disp_state_t real_fn = NULL;
    if (!real_fn) {
        real_fn = (fn_set_disp_state_t)dlsym(RTLD_NEXT, "_ZN20LayoutableWidgetBase12setDispStateEb");
    }
    if (real_fn) {
        real_fn(self, disp);
    }
    ui_thread_bootstrap_if_needed();
}

static bool is_touch_event(const zvp_infra_input_event_t *ev)
{
    if (!ev) return false;
    return (ev->w0 == ZVP_EV_W0_TOUCH_MAGIC) || ((ev->w1 & 0xFFFFu) == ZVP_EV_TYPE_TOUCH);
}

static void enqueue_action_mask(uint32_t act)
{
    uint32_t q_act = act & ~(ZVP_ACT_CONSUME_SYS | ZVP_ACT_DEFER_C1 | ZVP_ACT_REPLAY_C1 |
                             ZVP_ACT_DEFER_FN | ZVP_ACT_REPLAY_FN |
                             ZVP_ACT_DEFER_DEL | ZVP_ACT_REPLAY_DEL);
    if (q_act == ZVP_ACT_NONE) {
        return;
    }
    uint32_t tail = g_rt.q_tail;
    uint32_t next = (tail + 1u) % ZVP_ACT_QUEUE_SIZE;
    if (next != g_rt.q_head) {
        g_rt.act_queue[tail] = q_act;
        __sync_synchronize();
        g_rt.q_tail = next;
    }
}

static void enqueue_touch_sample(int16_t raw_x, int16_t raw_y, int16_t x, int16_t y, bool pressed)
{
    uint32_t tail = g_rt.tp_tail;
    uint32_t next = (tail + 1u) % ZVP_TOUCH_QUEUE_SIZE;
    if (next == g_rt.tp_head) {
        return;
    }
    g_rt.touch_queue[tail].raw_x = raw_x;
    g_rt.touch_queue[tail].raw_y = raw_y;
    g_rt.touch_queue[tail].x = x;
    g_rt.touch_queue[tail].y = y;
    g_rt.touch_queue[tail].pressed = pressed;
    __sync_synchronize();
    g_rt.tp_tail = next;
}

static void enqueue_keylog(uint32_t w0, uint32_t w2, bool consumed)
{
    uint32_t tail = g_rt.kl_tail;
    uint32_t next = (tail + 1u) % ZVP_KEYLOG_QUEUE_SIZE;
    if (next == g_rt.kl_head) {
        return;
    }
    g_rt.keylog_queue[tail].w0 = w0;
    g_rt.keylog_queue[tail].w2 = w2;
    g_rt.keylog_queue[tail].consumed = consumed;
    __sync_synchronize();
    g_rt.kl_tail = next;
}

static void enqueue_edge_diag(const zvp_edge_diag_sample_t *ed)
{
    if (!ed || g_rt.ed_total_cnt >= 30u) {
        return;
    }
    uint32_t tail = g_rt.ed_tail;
    uint32_t next = (tail + 1u) % ZVP_EDGE_DIAG_QUEUE_SIZE;
    if (next == g_rt.ed_head) {
        return;
    }
    g_rt.edge_diag_queue[tail] = *ed;
    g_rt.ed_total_cnt++;
    __sync_synchronize();
    g_rt.ed_tail = next;
}

#define ZVP_SUPPRESS_SLOTS 8u
typedef struct zvp_suppress_slot {
    volatile long tid;
    volatile uint64_t until_ms;
} zvp_suppress_slot_t;

static zvp_suppress_slot_t s_suppress_slots[ZVP_SUPPRESS_SLOTS];

static void mark_thread_suppress(long tid, bool enable)
{
    uint64_t deadline = enable ? (zvp_monotonic_ms() + 15u) : 0u;
    int empty_idx = -1;
    for (int i = 0; i < (int)ZVP_SUPPRESS_SLOTS; ++i) {
        if (s_suppress_slots[i].tid == tid) {
            s_suppress_slots[i].until_ms = deadline;
            __sync_synchronize();
            return;
        }
        if (empty_idx < 0 && s_suppress_slots[i].tid == 0L) {
            empty_idx = i;
        }
    }
    if (enable && empty_idx >= 0) {
        if (__sync_bool_compare_and_swap(&s_suppress_slots[empty_idx].tid, 0L, tid)) {
            s_suppress_slots[empty_idx].until_ms = deadline;
            __sync_synchronize();
        }
    }
}

static bool should_suppress_thread(long tid)
{
    uint64_t now = zvp_monotonic_ms();
    for (int i = 0; i < (int)ZVP_SUPPRESS_SLOTS; ++i) {
        if (s_suppress_slots[i].tid == tid) {
            uint64_t until = s_suppress_slots[i].until_ms;
            return (until != 0u && now <= until);
        }
    }
    return false;
}

static bool is_dial_event_id(unsigned long ev_id)
{
    uint32_t c = (uint32_t)ev_id;
    return (c >= 0x15070030u && c <= 0x1507004Fu) ||
           (c >= 0x150700D0u && c <= 0x150700DFu) ||
           (c >= 0x150701C0u && c <= 0x150701CFu);
}

static bool is_shutter_event_id(unsigned long ev_id)
{
    uint32_t c = (uint32_t)ev_id;
    return (c >= 0x15010020u && c <= 0x1501003Fu) ||
           (c >= 0x15010230u && c <= 0x1501029Fu);
}

static bool is_power_event_id(unsigned long ev_id)
{
    return zvp_input_is_power_keycode((uint32_t)ev_id);
}

static bool is_touch_event_id(unsigned long ev_id)
{
    uint32_t c = (uint32_t)ev_id;
    return (c == 0x11013001u || c == 0x11013008u ||
            c == 0x17005004u || c == 0x17005005u);
}

static bool is_sensor_noise_event_id(uint32_t ev_id)
{
    return zvp_input_is_sensor_noise_keycode(ev_id);
}

static void trigger_shutter_sound_if_enabled(uint64_t now)
{
    if (!g_rt.plugin_active || !g_rt.shutter_sound_enabled || zvp_runtime_is_power_quiescing()) {
        return;
    }
    if (zvp_shutter_should_play_on_key(&g_rt.shutter_burst, now)) {
        g_rt.last_shutter_trig_ms = now;
        /* 输入线程快路径只允许零阻塞播音（确保已在 UI 主线程提前 prepare） */
        (void)zvp_sound_play_prepared(&g_rt.sound, now);
    }
}

bool zvp_runtime_on_exposure_osal_msg(uint32_t msg_id,
                                      const uint8_t *pkt,
                                      uint32_t pkt_len,
                                      const char *src_tag)
{
    (void)msg_id;
    (void)src_tag;
    zvp_shutter_exp_pkt_t exp_pkt;
    if (!zvp_shutter_parse_osal_exposure_pkt(pkt, pkt_len, &exp_pkt)) {
        return false;
    }
#if ZVP_FEAT_FOCUS_BRACKET
    __atomic_add_fetch(&g_rt.fb_exp_seq, 1u, __ATOMIC_RELEASE);
#endif
    if (!g_rt.plugin_active || !g_rt.shutter_sound_enabled ||
        should_bypass_all() || zvp_runtime_is_power_quiescing()) {
        return false;
    }
    uint64_t now = zvp_monotonic_ms();
    if (zvp_shutter_should_play_on_exposure(&g_rt.shutter_burst, &exp_pkt, now)) {
        g_rt.last_shutter_trig_ms = now;
        return zvp_sound_play_prepared(&g_rt.sound, now);
    }
    return false;
}

static bool is_playback_open_fast(void)
{
#if defined(__arm__) && !defined(ZVP_HOST_TEST)
    typedef int (*fn_is_pb_open_t)(void);
    static fn_is_pb_open_t s_fn_pb = NULL;
    static volatile int s_looked = 0;
    fn_is_pb_open_t fn = __atomic_load_n(&s_fn_pb, __ATOMIC_ACQUIRE);
    if (!fn && !__atomic_load_n(&s_looked, __ATOMIC_RELAXED)) {
        fn = (fn_is_pb_open_t)dlsym(RTLD_DEFAULT, "_ZN18WrapperSettingUtil14isPlaybackOpenEv");
        if (fn) {
            __atomic_store_n(&s_fn_pb, fn, __ATOMIC_RELEASE);
        }
        __atomic_store_n(&s_looked, 1, __ATOMIC_RELEASE);
    }
    return fn ? (fn() != 0) : false;
#else
    return false;
#endif
}

static uint8_t probe_native_ui_open_mask_fast(void)
{
#if defined(__arm__) && !defined(ZVP_HOST_TEST)
    typedef bool (*fn_view_status_t)(void);
    static fn_view_status_t s_fn_menu = NULL;
    static volatile int s_looked_menu = 0;
    fn_view_status_t fn_m = __atomic_load_n(&s_fn_menu, __ATOMIC_ACQUIRE);
    if (!fn_m && !__atomic_load_n(&s_looked_menu, __ATOMIC_RELAXED)) {
        fn_m = (fn_view_status_t)dlsym(RTLD_DEFAULT, "_ZN27CmnForUseMultipleViewStatus22getMenuExistenceStatusEv");
        if (fn_m) {
            __atomic_store_n(&s_fn_menu, fn_m, __ATOMIC_RELEASE);
        }
        __atomic_store_n(&s_looked_menu, 1, __ATOMIC_RELEASE);
    }
    uint8_t mask = 0u;
    if (fn_m && fn_m()) {
        mask |= 0x01u;
    }
    if (zvp_menu_touch_is_fn_open_fast()) {
        mask |= 0x02u;
    }
    return mask;
#else
    return 0u;
#endif
}

static bool is_native_ui_open_fast(void)
{
    return probe_native_ui_open_mask_fast() != 0u;
}

/* 输入线程快路径：<10us，严禁磁盘 I/O、usleep、LVGL 或 libObj 调用 */
static uint32_t dispatch_event_fast(const zvp_infra_input_event_t *ev)
{
    if (!g_rt.plugin_active || !ev) {
        return ZVP_ACT_NONE;
    }

    if (is_touch_event(ev)) {
        /* libObj.so 0x11cb80 (callback_tp_raw) / 0x11e6ae 与实机坐标确认：
         * _InfraInputEvent 偏移 +4 (w1 低16位) = Y (0..479)，偏移 +6 (w1 高16位) = X (0..639) */
        int16_t raw_x = ZVP_TOUCH_UNPACK_X(ev->w1);
        int16_t raw_y = ZVP_TOUCH_UNPACK_Y(ev->w1);
        bool is_down = (ev->w2 != 0u);
        bool was_down = g_rt.input.touch_pressed;
        static uint8_t s_last_native_mask = 0u;
        if (is_down && !was_down &&
            !g_rt.input.menu_visible && !g_rt.input.lut_drawer_open) {
            g_rt.input.playback_active = is_playback_open_fast();
            s_last_native_mask = probe_native_ui_open_mask_fast();
            g_rt.input.native_ui_open = (s_last_native_mask != 0u);
            g_rt.input.palette_active = g_rt.palette.enabled;
        }
        uint32_t tact = zvp_input_process_touch(&g_rt.input, raw_x, raw_y, is_down);
        if (g_rt.ed_total_cnt < 30u &&
            (((raw_x <= 120 || raw_x >= 520) && is_down && !was_down) ||
             ((tact & ZVP_ACT_OPEN_LUT_DRAWER) != 0u))) {
            bool rot180 = zvp_input_is_ui_rotated_180(&g_rt.input);
            int16_t ui_x = raw_x < 0 ? 0 : (raw_x >= ZVP_SCREEN_WIDTH ? ZVP_SCREEN_WIDTH - 1 : raw_x);
            int16_t ui_y = raw_y < 0 ? 0 : (raw_y >= ZVP_SCREEN_HEIGHT ? ZVP_SCREEN_HEIGHT - 1 : raw_y);
            if (rot180) {
                ui_x = (int16_t)((ZVP_SCREEN_WIDTH - 1) - ui_x);
                ui_y = (int16_t)((ZVP_SCREEN_HEIGHT - 1) - ui_y);
            }
            zvp_edge_diag_sample_t ed;
            ed.raw_x = raw_x;
            ed.raw_y = raw_y;
            ed.ui_x = ui_x;
            ed.ui_y = ui_y;
            ed.tact = tact;
            ed.rot180 = rot180 ? 1u : 0u;
            ed.edge_en = g_rt.input.edge_swipe_enabled ? 1u : 0u;
            ed.menu = g_rt.input.menu_visible ? 1u : 0u;
            ed.drw = g_rt.input.lut_drawer_open ? 1u : 0u;
            ed.pal = g_rt.input.palette_active ? 1u : 0u;
            ed.pb = g_rt.input.playback_active ? 1u : 0u;
            ed.native_ui = s_last_native_mask;
            ed.watch = g_rt.input.edge_watch_active ? 1u : 0u;
            enqueue_edge_diag(&ed);
        }
        uint32_t drawer_ev = tact & (ZVP_ACT_OPEN_LUT_DRAWER | ZVP_ACT_CLOSE_LUT_DRAWER | ZVP_ACT_TOGGLE_LUT_DRAWER);
        if (drawer_ev != 0u) {
            enqueue_action_mask(drawer_ev);
        }
        if ((tact & ZVP_ACT_CONSUME_SYS) &&
            (tact & (ZVP_ACT_TOUCH_DOWN | ZVP_ACT_TOUCH_MOVE | ZVP_ACT_TOUCH_UP))) {
            enqueue_touch_sample(raw_x, raw_y, g_rt.input.touch_x, g_rt.input.touch_y, g_rt.input.touch_pressed);
            g_rt.touch_dirty = true;
            __sync_synchronize();
        }
        return (tact & ZVP_ACT_CONSUME_SYS) ? ZVP_ACT_CONSUME_SYS : ZVP_ACT_NONE;
    }

    uint32_t keycode = ev->w0;
    uint64_t now = zvp_monotonic_ms();
    if (zvp_input_step_power_state(&g_rt.power_off_seen, keycode, ev->w2)) {
        g_rt.power_resume_ms = now;
        __atomic_add_fetch(&g_rt.power_resume_seq, 1u, __ATOMIC_ACQ_REL);
    }
    /* S2 快门全按按下 (0x15010030)：不拦截，仅异步触发自定义快门音 */
    if (keycode == 0x15010030u && ev->w2 != 0u) {
        trigger_shutter_sound_if_enabled(now);
    }
    bool was_menu = g_rt.input.menu_visible || g_rt.input.lut_drawer_open;
    uint32_t kact = ZVP_ACT_NONE;
    if (!g_rt.input.menu_visible && !g_rt.input.lut_drawer_open &&
        (g_rt.input.extra_floats[2].visible || g_rt.input.extra_floats[3].visible) &&
        (keycode == ZVP_KEY_ENTER || keycode == ZVP_KEY_LEGACY_ENTER)) {
        bool is_press = (ev->w2 != 0u);
        kact = ZVP_ACT_CONSUME_SYS;
        if (is_press) {
            kact |= ZVP_ACT_NAV_ENTER;
        }
    } else if (zvp_input_is_dial_keycode(keycode)) {
        kact = zvp_input_process_dial(&g_rt.input, keycode, (int32_t)ev->w2);
    } else {
        if (zvp_input_is_zoom_keycode(keycode)) {
            zvp_zoom_func_t zf = (keycode == ZVP_KEY_ZOOM_W || keycode == ZVP_KEY_ZOOM_W_AUX)
                                     ? g_rt.input.zoom_w_func
                                     : g_rt.input.zoom_t_func;
            if (zf != ZVP_ZOOM_FUNC_STOCK && zf != ZVP_ZOOM_FUNC_DISABLE) {
                g_rt.input.playback_active = is_playback_open_fast();
                if (zf == ZVP_ZOOM_FUNC_LUT_DRAWER) {
                    g_rt.input.native_ui_open = is_native_ui_open_fast();
                    g_rt.input.palette_active = g_rt.palette.enabled;
                }
            } else {
                g_rt.input.playback_active = false;
            }
        } else if ((keycode == ZVP_KEY_DELETE && g_rt.input.safety_hotkey != 0u) ||
                   (keycode == ZVP_KEY_FN && g_rt.input.safety_hotkey == 3u)) {
            g_rt.input.playback_active = is_playback_open_fast();
        }
        bool is_press = (ev->w2 != 0u);
        kact = zvp_input_process_key(&g_rt.input, keycode, is_press, now);
    }
    bool consumed = (kact & ZVP_ACT_CONSUME_SYS) != 0u;
    if (kact != ZVP_ACT_NONE) {
        enqueue_action_mask(kact);
    }
    bool is_c1_key = (keycode == g_rt.input.c1_keycode || keycode == ZVP_KEY_C1_DEFOCUS_AUX);
    bool is_fn_key = (keycode == ZVP_KEY_FN);
    bool is_del_key = (keycode == ZVP_KEY_DELETE && g_rt.input.safety_hotkey != 0u);
    bool is_zoom_key = zvp_input_is_zoom_keycode(keycode);
    if ((was_menu || g_rt.input.menu_visible || g_rt.input.lut_drawer_open ||
         is_c1_key || is_fn_key || is_del_key ||
         is_zoom_key || is_power_event_id(keycode)) &&
        keycode != 0u && !is_sensor_noise_event_id(keycode)) {
        enqueue_keylog(keycode, ev->w2, consumed);
    }
    return kact;
}

typedef struct zvp_deferred_key_pkt {
    bool is_snd;
    void *fn;
    int dev;
    zvp_infra_input_event_t ev;
} zvp_deferred_key_pkt_t;

#define ZVP_DEFER_CHAN_C1  0
#define ZVP_DEFER_CHAN_FN  1
#define ZVP_DEFER_CHAN_DEL 2
#define ZVP_DEFER_CHAN_CNT 3
#define ZVP_KEY_DEFER_MAX  4u
static zvp_deferred_key_pkt_t s_defer_pkts[ZVP_DEFER_CHAN_CNT][ZVP_KEY_DEFER_MAX];
static uint32_t s_defer_cnt[ZVP_DEFER_CHAN_CNT] = {0u, 0u, 0u};
static volatile long s_key_dispatch_tid = 0;

static void record_deferred_pkt(int chan, bool is_snd, void *fn, int dev, const zvp_infra_input_event_t *ev)
{
    if (!ev || !fn || chan < 0 || chan >= ZVP_DEFER_CHAN_CNT) {
        return;
    }
    if ((chan == ZVP_DEFER_CHAN_C1  && ev->w0 == g_rt.input.c1_keycode) ||
        (chan == ZVP_DEFER_CHAN_FN  && ev->w0 == ZVP_KEY_FN) ||
        (chan == ZVP_DEFER_CHAN_DEL && ev->w0 == ZVP_KEY_DELETE)) {
        s_defer_cnt[chan] = 0u;
    }
    uint32_t cnt = s_defer_cnt[chan];
    for (uint32_t i = 0u; i < cnt; i++) {
        if (s_defer_pkts[chan][i].is_snd == is_snd &&
            s_defer_pkts[chan][i].ev.w0 == ev->w0) {
            return;
        }
    }
    if (cnt < ZVP_KEY_DEFER_MAX) {
        s_defer_pkts[chan][cnt].is_snd = is_snd;
        s_defer_pkts[chan][cnt].fn = fn;
        s_defer_pkts[chan][cnt].dev = dev;
        s_defer_pkts[chan][cnt].ev = *ev;
        s_defer_cnt[chan] = cnt + 1u;
    }
}

static void replay_deferred_pkts(int chan)
{
    if (chan < 0 || chan >= ZVP_DEFER_CHAN_CNT) {
        return;
    }
    uint32_t cnt = s_defer_cnt[chan];
    s_defer_cnt[chan] = 0u;
    for (uint32_t i = 0u; i < cnt; i++) {
        zvp_deferred_key_pkt_t *p = &s_defer_pkts[chan][i];
        if (!p->fn) {
            continue;
        }
        if (p->is_snd) {
            ((fn_snd_event_t)p->fn)(&p->ev);
        } else {
            ((fn_cb_panel_t)p->fn)(p->dev, &p->ev);
        }
    }
}

static int dispatch_key_entry_impl(const char *cb_tag, bool is_snd, void *fn_ptr, int dev, zvp_infra_input_event_t *ev)
{
    long tid = zvp_gettid();
    if (__sync_bool_compare_and_swap(&s_key_dispatch_tid, 0L, tid)) {
        uint32_t kact = dispatch_event_fast(ev);
        bool consumed = (kact & ZVP_ACT_CONSUME_SYS) != 0u;
        if (kact & ZVP_ACT_DEFER_C1) {
            record_deferred_pkt(ZVP_DEFER_CHAN_C1, is_snd, fn_ptr, dev, ev);
        }
        if (kact & ZVP_ACT_DEFER_FN) {
            record_deferred_pkt(ZVP_DEFER_CHAN_FN, is_snd, fn_ptr, dev, ev);
        }
        if (kact & ZVP_ACT_DEFER_DEL) {
            record_deferred_pkt(ZVP_DEFER_CHAN_DEL, is_snd, fn_ptr, dev, ev);
        }
        uint32_t remap_kc = 0u;
        if (kact & (ZVP_ACT_ZOOM_W_REMAP | ZVP_ACT_ZOOM_T_REMAP)) {
            bool is_w = (kact & ZVP_ACT_ZOOM_W_REMAP) != 0u;
            remap_kc = zvp_zoom_func_target_keycode(&g_rt.input, is_w);
        }
        bool has_remap = (remap_kc != 0u);
        bool suppress = consumed && !has_remap;
        mark_thread_suppress(tid, suppress);
        if (suppress) {
            __sync_bool_compare_and_swap(&s_key_dispatch_tid, tid, 0L);
            return 0;
        }
        if (has_remap) {
            zvp_infra_input_event_t remapped_ev = *ev;
            remapped_ev.w0 = remap_kc;
            enqueue_keylog(remap_kc, 0x7A000000u | (ev->w2 ? 1u : 0u), false);
            int ret = 0;
            if (fn_ptr) {
                ret = is_snd ? ((fn_snd_event_t)fn_ptr)(&remapped_ev)
                             : ((fn_cb_panel_t)fn_ptr)(dev, &remapped_ev);
            }
            __sync_bool_compare_and_swap(&s_key_dispatch_tid, tid, 0L);
            return ret;
        }
        if (kact & ZVP_ACT_REPLAY_C1) {
            replay_deferred_pkts(ZVP_DEFER_CHAN_C1);
        }
        if (kact & ZVP_ACT_REPLAY_FN) {
            replay_deferred_pkts(ZVP_DEFER_CHAN_FN);
        }
        if (kact & ZVP_ACT_REPLAY_DEL) {
            replay_deferred_pkts(ZVP_DEFER_CHAN_DEL);
        }
        int ret = 0;
        if (fn_ptr) {
            ret = is_snd ? ((fn_snd_event_t)fn_ptr)(ev)
                         : ((fn_cb_panel_t)fn_ptr)(dev, ev);
        }
        __sync_bool_compare_and_swap(&s_key_dispatch_tid, tid, 0L);
        return ret;
    }
    if (!fn_ptr) {
        return 0;
    }
    return is_snd ? ((fn_snd_event_t)fn_ptr)(ev)
                  : ((fn_cb_panel_t)fn_ptr)(dev, ev);
}

int snd_InfraInputEvent_to_InputServant(zvp_infra_input_event_t *ev)
{
    static fn_snd_event_t real_fn = NULL;
    if (!real_fn) {
        real_fn = (fn_snd_event_t)dlsym(RTLD_NEXT, "snd_InfraInputEvent_to_InputServant");
    }
    if (should_bypass_all()) {
        return real_fn ? real_fn(ev) : 0;
    }
    return dispatch_key_entry_impl("snd", true, (void *)real_fn, 0, ev);
}

static int dispatch_key_cb_common(const char *cb_tag, fn_cb_panel_t *real_cache, const char *sym, int dev, zvp_infra_input_event_t *ev)
{
    if (!*real_cache) {
        *real_cache = (fn_cb_panel_t)dlsym(RTLD_NEXT, sym);
    }
    if (should_bypass_all()) {
        return *real_cache ? (*real_cache)(dev, ev) : 0;
    }
    return dispatch_key_entry_impl(cb_tag, false, (void *)(*real_cache), dev, ev);
}

int _ZN12InputService14callback_panelEiP16_InfraInputEvent(int dev, zvp_infra_input_event_t *ev)
{
    static fn_cb_panel_t real_fn = NULL;
    return dispatch_key_cb_common("panel", &real_fn, "_ZN12InputService14callback_panelEiP16_InfraInputEvent", dev, ev);
}

int _ZN12InputService15callback_directEiP16_InfraInputEvent(int dev, zvp_infra_input_event_t *ev)
{
    static fn_cb_panel_t real_fn = NULL;
    return dispatch_key_cb_common("direct", &real_fn, "_ZN12InputService15callback_directEiP16_InfraInputEvent", dev, ev);
}

int _ZN12InputService16callback_convertEiP16_InfraInputEvent(int dev, zvp_infra_input_event_t *ev)
{
    static fn_cb_panel_t real_fn = NULL;
    return dispatch_key_cb_common("conv", &real_fn, "_ZN12InputService16callback_convertEiP16_InfraInputEvent", dev, ev);
}

int _ZN12InputService53callback_direct_not_user_operation_and_not_reload_mssEiP16_InfraInputEvent(int dev, zvp_infra_input_event_t *ev)
{
    static fn_cb_panel_t real_fn = NULL;
    return dispatch_key_cb_common("direct_nomss", &real_fn, "_ZN12InputService53callback_direct_not_user_operation_and_not_reload_mssEiP16_InfraInputEvent", dev, ev);
}

int _ZN12InputService20callback_convert_capEiP16_InfraInputEvent(int dev, zvp_infra_input_event_t *ev)
{
    static fn_cb_panel_t real_fn = NULL;
    return dispatch_key_cb_common("conv_cap", &real_fn, "_ZN12InputService20callback_convert_capEiP16_InfraInputEvent", dev, ev);
}

int _ZN12InputService26callback_convert_focus_magEiP16_InfraInputEvent(int dev, zvp_infra_input_event_t *ev)
{
    static fn_cb_panel_t real_fn = NULL;
    return dispatch_key_cb_common("conv_fmag", &real_fn, "_ZN12InputService26callback_convert_focus_magEiP16_InfraInputEvent", dev, ev);
}

int _ZN12InputService26callback_dial_signed_speedEiP16_InfraInputEvent(int dev, zvp_infra_input_event_t *ev)
{
    static fn_cb_panel_t real_fn = NULL;
    return dispatch_key_cb_common("dial_spd", &real_fn, "_ZN12InputService26callback_dial_signed_speedEiP16_InfraInputEvent", dev, ev);
}

int _ZN12InputService18callback_mode_dialEiP16_InfraInputEvent(int dev, zvp_infra_input_event_t *ev)
{
    static fn_cb_panel_t real_fn = NULL;
    return dispatch_key_cb_common("mode_dial", &real_fn, "_ZN12InputService18callback_mode_dialEiP16_InfraInputEvent", dev, ev);
}

static volatile long s_tp_dispatch_tid = 0;

static int dispatch_tp_cb_common(fn_cb_tp_t *real_cache, const char *sym, int dev, zvp_infra_input_event_t *ev)
{
    if (!*real_cache) {
        *real_cache = (fn_cb_tp_t)dlsym(RTLD_NEXT, sym);
    }
    if (should_bypass_all()) {
        return *real_cache ? (*real_cache)(dev, ev) : 0;
    }
    long tid = zvp_gettid();
    if (__sync_bool_compare_and_swap(&s_tp_dispatch_tid, 0L, tid)) {
        bool consumed = dispatch_event_fast(ev);
        mark_thread_suppress(tid, consumed);
        if (consumed) {
            __sync_bool_compare_and_swap(&s_tp_dispatch_tid, tid, 0L);
            return 0;
        }
        int ret = *real_cache ? (*real_cache)(dev, ev) : 0;
        __sync_bool_compare_and_swap(&s_tp_dispatch_tid, tid, 0L);
        return ret;
    }
    return *real_cache ? (*real_cache)(dev, ev) : 0;
}

int _ZN12InputService11callback_tpEiP16_InfraInputEvent(int dev, zvp_infra_input_event_t *ev)
{
    static fn_cb_tp_t real_fn = NULL;
    return dispatch_tp_cb_common(&real_fn, "_ZN12InputService11callback_tpEiP16_InfraInputEvent", dev, ev);
}

int _ZN12InputService15callback_tp_rawEiP16_InfraInputEvent(int dev, zvp_infra_input_event_t *ev)
{
    static fn_cb_tp_t real_fn = NULL;
    return dispatch_tp_cb_common(&real_fn, "_ZN12InputService15callback_tp_rawEiP16_InfraInputEvent", dev, ev);
}

typedef void (*fn_post_mouse_btn_t)(void *, unsigned char, unsigned char, const void *);
typedef void (*fn_post_mouse_move_t)(void *, unsigned char, short, short, const void *);

void _ZN2ux6wgtsys12WidgetSystem14postMousePressEhhNS_4core8MsecTimeE(void *self, unsigned char id, unsigned char btn, const void *msec)
{
    static fn_post_mouse_btn_t real_fn = NULL;
    if (!real_fn) {
        real_fn = (fn_post_mouse_btn_t)dlsym(RTLD_NEXT, "_ZN2ux6wgtsys12WidgetSystem14postMousePressEhhNS_4core8MsecTimeE");
    }
    if (g_rt.plugin_active &&
        (g_rt.input.menu_visible || g_rt.input.lut_drawer_open || g_rt.input.mini_touch_active ||
         g_rt.input.edge_watch_active || g_rt.input.edge_swipe_consumed_until_up)) {
        return;
    }
    if (real_fn) {
        real_fn(self, id, btn, msec);
    }
}

void _ZN2ux6wgtsys12WidgetSystem13postMouseMoveEhssNS_4core8MsecTimeE(void *self, unsigned char id, short x, short y, const void *msec)
{
    static fn_post_mouse_move_t real_fn = NULL;
    if (!real_fn) {
        real_fn = (fn_post_mouse_move_t)dlsym(RTLD_NEXT, "_ZN2ux6wgtsys12WidgetSystem13postMouseMoveEhssNS_4core8MsecTimeE");
    }
    if (g_rt.plugin_active &&
        (g_rt.input.menu_visible || g_rt.input.lut_drawer_open || g_rt.input.mini_touch_active ||
         g_rt.input.edge_watch_active || g_rt.input.edge_swipe_consumed_until_up)) {
        return;
    }
    if (real_fn) {
        real_fn(self, id, x, y, msec);
    }
}

void _ZN2ux6wgtsys12WidgetSystem16postMouseReleaseEhhNS_4core8MsecTimeE(void *self, unsigned char id, unsigned char btn, const void *msec)
{
    static fn_post_mouse_btn_t real_fn = NULL;
    if (!real_fn) {
        real_fn = (fn_post_mouse_btn_t)dlsym(RTLD_NEXT, "_ZN2ux6wgtsys12WidgetSystem16postMouseReleaseEhhNS_4core8MsecTimeE");
    }
    if (g_rt.plugin_active &&
        (g_rt.input.menu_visible || g_rt.input.lut_drawer_open || g_rt.input.mini_touch_active ||
         g_rt.input.edge_watch_active || g_rt.input.edge_swipe_consumed_until_up ||
         g_rt.input.mini_suppress_release)) {
        g_rt.input.mini_suppress_release = false;
        return;
    }
    if (real_fn) {
        real_fn(self, id, btn, msec);
    }
}

uint32_t zvp_runtime_get_exposure_seq(void)
{
#if ZVP_FEAT_FOCUS_BRACKET
    return __atomic_load_n(&g_rt.fb_exp_seq, __ATOMIC_ACQUIRE);
#else
    return 0u;
#endif
}

uint32_t zvp_runtime_get_write_still_seq(void)
{
    return zvp_capture_get_write_still_seq();
}

static void *volatile s_cached_input_svc = NULL;
static volatile uint32_t s_fb_virtual_shutter_mask = 0u;

void zvp_runtime_set_virtual_shutter(bool s1_down, bool s2_down)
{
    uint32_t mask = (s1_down ? 1u : 0u) | (s2_down ? 2u : 0u);
    __atomic_store_n(&s_fb_virtual_shutter_mask, mask, __ATOMIC_RELEASE);
}

#if defined(__arm__) && !defined(ZVP_HOST_TEST)
static int fb_spoof_input_event_status(void *out_list, const void *in_list, int orig_ret)
{
    if (!out_list || !in_list || should_bypass_all()) {
        return orig_ret;
    }
    uint32_t mask = __atomic_load_n(&s_fb_virtual_shutter_mask, __ATOMIC_ACQUIRE);
    int q_ev = 0;
    if (!zvp_bridge_plist_read_int(in_list, 0x17005003ul, &q_ev)) {
        return orig_ret;
    }
    uint32_t ev32 = (uint32_t)q_ev;
    bool is_s1_q = (ev32 == 0x15010020u || ev32 == 0x15010022u);
    bool is_s2_q = (ev32 == 0x15010030u || ev32 == 0x15010032u);
    if (!is_s1_q && !is_s2_q) {
        return orig_ret;
    }
    bool want_press = (is_s1_q && (mask & 1u) != 0u) || (is_s2_q && (mask & 2u) != 0u);
    if (want_press) {
        if (zvp_bridge_plist_set_int(out_list, 0x17005008ul, 2)) {
            return 1;
        }
    }
    return orig_ret;
}

typedef int (*fn_get_input_ev_stat3_t)(void *out_list, const void *in_list, int dual_mode);
typedef int (*fn_get_input_ev_stat2_t)(void *out_list, const void *in_list);

int _ZN12InputService19getInputEventStatusEP9ParamListPKS0_i(void *out_list, const void *in_list, int dual_mode)
{
    static fn_get_input_ev_stat3_t real_fn = NULL;
    fn_get_input_ev_stat3_t fn = __atomic_load_n(&real_fn, __ATOMIC_ACQUIRE);
    if (!fn) {
        fn = (fn_get_input_ev_stat3_t)dlsym(RTLD_NEXT, "_ZN12InputService19getInputEventStatusEP9ParamListPKS0_i");
        if (fn) {
            __atomic_store_n(&real_fn, fn, __ATOMIC_RELEASE);
        }
    }
    int ret = fn ? fn(out_list, in_list, dual_mode) : 0;
    return fb_spoof_input_event_status(out_list, in_list, ret);
}

int _ZN12InputService19getInputEventStatusEP9ParamListPKS0_(void *out_list, const void *in_list)
{
    static fn_get_input_ev_stat2_t real_fn = NULL;
    fn_get_input_ev_stat2_t fn = __atomic_load_n(&real_fn, __ATOMIC_ACQUIRE);
    if (!fn) {
        fn = (fn_get_input_ev_stat2_t)dlsym(RTLD_NEXT, "_ZN12InputService19getInputEventStatusEP9ParamListPKS0_");
        if (fn) {
            __atomic_store_n(&real_fn, fn, __ATOMIC_RELEASE);
        }
    }
    int ret = fn ? fn(out_list, in_list) : 0;
    return fb_spoof_input_event_status(out_list, in_list, ret);
}
#endif

int zvp_runtime_inject_input_event(uint32_t ev_id)
{
#if defined(__arm__) && !defined(ZVP_HOST_TEST)
    typedef void (*fn_push_filter_t)(void *self, void *ev);
    typedef void (*fn_add_param_t)(void *ev, unsigned long key, void *param);
    static void **s_inst_ptr = NULL;
    static fn_cb_panel_t s_cb_conv = NULL;
    static fn_create_event_t s_create_ev = NULL;
    static fn_push_filter_t s_push_ev = NULL;
    static fn_add_param_t s_add_param = NULL;
    static volatile int s_probed = 0;

    int probed_now = __atomic_load_n(&s_probed, __ATOMIC_ACQUIRE);
    if (!probed_now) {
        void *lib_obj_h = dlopen("/usr/lib/libObj.so", RTLD_NOLOAD | RTLD_LAZY);
        s_inst_ptr  = (void **)dlsym(lib_obj_h ? lib_obj_h : RTLD_DEFAULT, "_ZN12InputService13m_pMyInstanceE");
        s_cb_conv   = (fn_cb_panel_t)dlsym(RTLD_NEXT, "_ZN12InputService16callback_convertEiP16_InfraInputEvent");
        if (!s_cb_conv && lib_obj_h) {
            s_cb_conv = (fn_cb_panel_t)dlsym(lib_obj_h, "_ZN12InputService16callback_convertEiP16_InfraInputEvent");
        }
        s_create_ev = (fn_create_event_t)dlsym(RTLD_NEXT, "_ZN12InputService11createEventEmh");
        if (!s_create_ev) {
            s_create_ev = (fn_create_event_t)dlsym(lib_obj_h ? lib_obj_h : RTLD_DEFAULT, "_ZN12InputService11createEventEmh");
        }
        s_push_ev   = (fn_push_filter_t)dlsym(lib_obj_h ? lib_obj_h : RTLD_DEFAULT, "_ZN12InputService15pushFilterEventEP5Event");
        s_add_param = (fn_add_param_t)dlsym(lib_obj_h ? lib_obj_h : RTLD_DEFAULT, "_ZN5Event12addParameterEmP9ParamBase");
        __atomic_store_n(&s_probed, 1, __ATOMIC_RELEASE);
        zvp_logf("[fb] input syms: inst=%p conv=%p create=%p push=%p addp=%p",
                 (void *)s_inst_ptr, (void *)s_cb_conv, (void *)s_create_ev,
                 (void *)s_push_ev, (void *)s_add_param);
    }

    if (s_cb_conv) {
        uint32_t edge = ev_id & 0xFu;
        bool is_press = (edge == 2u);
        bool is_rel   = (edge == 1u);
        zvp_infra_input_event_t pkt;
        memset(&pkt, 0, sizeof(pkt));
        pkt.w0 = ev_id & ~0xFu;
        pkt.w2 = is_press ? 1u : 0u;
        pkt.w3 = is_rel   ? 1u : 0u;
        pkt.w4 = 1u;
        zvp_logf("[fb] inject via cb_conv: ev=0x%08x w0=0x%08x w2=%u w3=%u",
                 (unsigned)ev_id, (unsigned)pkt.w0, (unsigned)pkt.w2, (unsigned)pkt.w3);
        (void)s_cb_conv(3, &pkt);
        return 0;
    }

    void *svc = s_inst_ptr ? *s_inst_ptr : NULL;
    void *cached_svc = __atomic_load_n(&s_cached_input_svc, __ATOMIC_ACQUIRE);
    if (!svc) {
        svc = cached_svc;
    }
    if (!svc || !s_create_ev || !s_push_ev || !s_add_param) {
        return -ENOSYS;
    }
    void *p27 = zvp_bridge_clone_param_int(0);
    void *p28 = p27 ? zvp_bridge_clone_param_int(0) : NULL;
    void *p32 = p28 ? zvp_bridge_clone_param_int(0) : NULL;
    if (!p27 || !p28 || !p32) {
        zvp_bridge_destroy_param(p27);
        zvp_bridge_destroy_param(p28);
        zvp_bridge_destroy_param(p32);
        return -ENOMEM;
    }
    void *ev = s_create_ev(svc, (unsigned long)ev_id, 4u);
    if (!ev) {
        zvp_bridge_destroy_param(p27);
        zvp_bridge_destroy_param(p28);
        zvp_bridge_destroy_param(p32);
        return -ENOMEM;
    }
    s_add_param(ev, 27ul, p27);
    s_add_param(ev, 28ul, p28);
    s_add_param(ev, 32ul, p32);
    s_push_ev(svc, ev);
    return 0;
#else
    (void)ev_id;
    return -ENOSYS;
#endif
}

/* 总闸：libObj.so 内 callback_panel / callback_direct / callback_convert / callback_tp 全部走此 PLT 分配 Event。
 * 当事件已被插件消费时直接返回 NULL，Sony 调用方安全跳过 pushFilterEvent / pushEvent，零泄露零透传。 */
void *_ZN12InputService11createEventEmh(void *self, unsigned long ev_id, unsigned char flag)
{
    static fn_create_event_t real_fn = NULL;
    if (!real_fn) {
        real_fn = (fn_create_event_t)dlsym(RTLD_NEXT, "_ZN12InputService11createEventEmh");
    }
    if (self) {
        __atomic_store_n(&s_cached_input_svc, self, __ATOMIC_RELEASE);
    }
    if (should_bypass_all()) {
        return real_fn ? real_fn(self, ev_id, flag) : NULL;
    }
    long tid = zvp_gettid();
    if (should_suppress_thread(tid)) {
        return NULL;
    }
    if (g_rt.plugin_active) {
        uint32_t ev32_s = (uint32_t)ev_id;
        if ((ev32_s & 0xFFFFFFF0u) == 0x15010030u && (ev32_s == 0x15010030u || (ev32_s & 0xFu) == 2u)) {
            trigger_shutter_sound_if_enabled(zvp_monotonic_ms());
        }
        /* 防御性拦截：若禁用 W/T 或开启重映射且不在回放模式，阻止旁路变焦事件漏进 createEvent */
        uint32_t base_s = ev32_s & 0xFFFFFFF0u;
        if (base_s == ZVP_KEY_ZOOM_W && g_rt.input.zoom_w_func == ZVP_ZOOM_FUNC_DISABLE) {
            return NULL;
        }
        if (base_s == ZVP_KEY_ZOOM_T && g_rt.input.zoom_t_func == ZVP_ZOOM_FUNC_DISABLE) {
            return NULL;
        }
    }
    if (g_rt.plugin_active && (g_rt.input.menu_visible || g_rt.input.lut_drawer_open)) {
        if (is_touch_event_id(ev_id)) {
            return NULL;
        }
        uint32_t ev32 = (uint32_t)ev_id;
        /* 实机日志确认：ZV-E10 轮盘中心 OK 键走 viewUnified2.so 0x429b14 直接调用 createEvent，
         * 不经过 snd_InfraInputEvent_to_InputServant：按下=0x15010042，松开=0x15010041，连发=0x15010044 */
        if (ev32 == ZVP_EV_ENTER_PRESS || ev32 == ZVP_EV_ENTER_RELEASE) {
            bool is_press = (ev32 == ZVP_EV_ENTER_PRESS);
            uint32_t kact = zvp_input_process_key(&g_rt.input, ZVP_KEY_ENTER, is_press, zvp_monotonic_ms());
            if (kact != ZVP_ACT_NONE) {
                enqueue_action_mask(kact);
            }
        }
        uint32_t hi = ev32 & 0xFFFF0000u;
        bool is_input_group = (hi == 0x15010000u || hi == 0x15020000u ||
                               hi == 0x15030000u || hi == 0x15040000u ||
                               hi == 0x15050000u || hi == 0x15070000u);
        if (is_input_group && !is_shutter_event_id(ev_id) &&
            !is_power_event_id(ev_id) &&
            !is_sensor_noise_event_id((uint32_t)ev_id)) {
            enqueue_keylog((uint32_t)ev_id, 0xCE000000u | (uint32_t)flag, true);
        }
        if (((hi == 0x15010000u || hi == 0x15020000u || hi == 0x15030000u) &&
             !is_shutter_event_id(ev_id) && !is_power_event_id(ev_id)) ||
            is_dial_event_id(ev_id)) {
            return NULL;
        }
    }
    return real_fn ? real_fn(self, ev_id, flag) : NULL;
}

void _ZN12InputService13setFlipStatusEbb(void *self, bool flip, bool b2)
{
    static fn_set_flip_t real_fn = NULL;
    if (!real_fn) {
        real_fn = (fn_set_flip_t)dlsym(RTLD_NEXT, "_ZN12InputService13setFlipStatusEbb");
    }
    if (should_bypass_all()) {
        if (real_fn) real_fn(self, flip, b2);
        return;
    }
    bool prev_rot = zvp_input_is_ui_rotated_180(&g_rt.input);
    zvp_input_update_flip(&g_rt.input, flip);
    if (real_fn) {
        real_fn(self, flip, b2);
    }
    if (prev_rot != zvp_input_is_ui_rotated_180(&g_rt.input)) {
        g_rt.flip_dirty = true;
        __sync_synchronize();
    }
}

void _ZN12InputService16setViewCoordR180Eb(void *self, bool r180)
{
    static fn_set_r180_t real_fn = NULL;
    if (!real_fn) {
        real_fn = (fn_set_r180_t)dlsym(RTLD_NEXT, "_ZN12InputService16setViewCoordR180Eb");
    }
    if (should_bypass_all()) {
        if (real_fn) real_fn(self, r180);
        return;
    }
    bool prev_rot = zvp_input_is_ui_rotated_180(&g_rt.input);
    zvp_input_update_flip(&g_rt.input, r180);
    if (real_fn) {
        real_fn(self, r180);
    }
    if (prev_rot != zvp_input_is_ui_rotated_180(&g_rt.input)) {
        g_rt.flip_dirty = true;
        __sync_synchronize();
    }
}

/* ============================================================================
 * 音频系统拦截与动态重映射钩子 (ObjSystemSound / GlobalAccessor / fopen)
 * ========================================================================== */

typedef void     (*fn_ga_set_cat_t)(void *self, unsigned int cat_id);
typedef void     (*fn_ga_reg_sw_t)(void *self, unsigned int idx, void *ptr);
typedef int      (*fn_issue_async_t)(void *obj_if, void *msg);
typedef uint32_t (*fn_msg_get_cat_t)(const void *msg);

static void *volatile s_sound_ga = NULL;

void _ZN14GlobalAccessor16SetObjCategoryIDEj(void *self, unsigned int cat_id)
{
    static fn_ga_set_cat_t real_fn = NULL;
    fn_ga_set_cat_t fn = __atomic_load_n(&real_fn, __ATOMIC_ACQUIRE);
    if (!fn) {
        fn = (fn_ga_set_cat_t)dlsym(RTLD_NEXT, "_ZN14GlobalAccessor16SetObjCategoryIDEj");
        if (fn) {
            __atomic_store_n(&real_fn, fn, __ATOMIC_RELEASE);
        }
    }
    if (!should_bypass_all() && cat_id == 0x3410u) {
        __atomic_store_n(&s_sound_ga, self, __ATOMIC_RELEASE);
    }
    if (fn) {
        fn(self, cat_id);
    }
}

void _ZN14GlobalAccessor13RegistSwBlockEjPv(void *self, unsigned int idx, void *ptr)
{
    static fn_ga_reg_sw_t real_fn = NULL;
    fn_ga_reg_sw_t fn = __atomic_load_n(&real_fn, __ATOMIC_ACQUIRE);
    if (!fn) {
        fn = (fn_ga_reg_sw_t)dlsym(RTLD_NEXT, "_ZN14GlobalAccessor13RegistSwBlockEjPv");
        if (fn) {
            __atomic_store_n(&real_fn, fn, __ATOMIC_RELEASE);
        }
    }
    if (!should_bypass_all()) {
        void *ga = __atomic_load_n(&s_sound_ga, __ATOMIC_ACQUIRE);
        if (self && self == ga && idx == 2u && ptr) {
            zvp_sound_on_sys_data(ptr);
        }
    }
    if (fn) {
        fn(self, idx, ptr);
    }
}

int _ZN3MWF5ObjIf17IssueCommandAsyncEPvPNS_6ObjMsgE(void *obj_if, void *msg)
{
    static fn_issue_async_t real_fn = NULL;
    static fn_msg_get_cat_t get_cat_fn = NULL;
    fn_issue_async_t fn = __atomic_load_n(&real_fn, __ATOMIC_ACQUIRE);
    if (!fn) {
        fn = (fn_issue_async_t)dlsym(RTLD_NEXT, "_ZN3MWF5ObjIf17IssueCommandAsyncEPvPNS_6ObjMsgE");
        if (fn) {
            __atomic_store_n(&real_fn, fn, __ATOMIC_RELEASE);
        }
    }
    if (!should_bypass_all() && obj_if && msg) {
        fn_msg_get_cat_t cat_fn = __atomic_load_n(&get_cat_fn, __ATOMIC_ACQUIRE);
        if (!cat_fn) {
            cat_fn = (fn_msg_get_cat_t)dlsym(RTLD_DEFAULT, "_ZNK3MWF6ObjMsg13GetCategoryIdEv");
            if (cat_fn) {
                __atomic_store_n(&get_cat_fn, cat_fn, __ATOMIC_RELEASE);
            }
        }
        if (cat_fn && cat_fn(msg) == 0x3410u) {
            zvp_sound_on_obj_if(obj_if);
        }
    }
    return fn ? fn(obj_if, msg) : -1;
}

/* ============================================================================
 * 纵横比取景视图状态监测与 VdfCh 布局被动观察钩子（绝不篡改原厂参数）
 * ========================================================================== */

typedef int  (*fn_vdf_set_yuv_t)(void *self, const void *prm);
typedef int  (*fn_vdf_get_yuv_t)(void *self, const void *req, void *comp);
typedef int  (*fn_vdf_get_panel_aspect_t)(void *self, void *comp);
typedef bool (*fn_view_bool_getter_t)(void);

void zvp_aspect_poll_native_view_state(bool *out_changed)
{
    static int s_resolved = 0;
    static fn_view_bool_getter_t fn_menu = NULL;
    static fn_view_bool_getter_t fn_pb = NULL;
    static fn_view_bool_getter_t fn_pb_open = NULL;
    static fn_view_bool_getter_t fn_panel_16_9 = NULL;

    if (!s_resolved) {
        s_resolved = 1;
        fn_menu = (fn_view_bool_getter_t)dlsym(RTLD_DEFAULT, "_ZN27CmnForUseMultipleViewStatus22getMenuExistenceStatusEv");
        fn_pb = (fn_view_bool_getter_t)dlsym(RTLD_DEFAULT, "_ZN27CmnForUseMultipleViewStatus20getPbExistenceStatusEv");
        fn_pb_open = (fn_view_bool_getter_t)dlsym(RTLD_DEFAULT, "_ZN18WrapperSettingUtil14isPlaybackOpenEv");
        fn_panel_16_9 = (fn_view_bool_getter_t)dlsym(RTLD_DEFAULT, "_ZN21CmnViewFeatureManager17isPanelAspect16_9Ev");
        zvp_logf("视图状态符号解析: menu=%p pb=%p pb_open=%p p16_9=%p",
                 (void *)fn_menu, (void *)fn_pb, (void *)fn_pb_open, (void *)fn_panel_16_9);
    }

    bool in_menu = fn_menu ? fn_menu() : false;
    bool in_pb = (fn_pb && fn_pb()) || (fn_pb_open && fn_pb_open());

    bool changed = false;
    if (g_rt.aspect.hw.camera_in_menu != in_menu ||
        g_rt.aspect.hw.camera_in_playback != in_pb) {
        zvp_aspect_update_camera_ui_state(&g_rt.aspect, in_menu, in_pb);
        changed = true;
    }

    if (fn_panel_16_9) {
        bool p16 = fn_panel_16_9();
        if (!g_rt.aspect.hw.panel_aspect_valid ||
            g_rt.aspect.hw.panel_is_16_9 != p16) {
            zvp_aspect_update_panel_aspect(&g_rt.aspect, p16,
                                           g_rt.aspect.hw.vdf_panel_raw[0],
                                           g_rt.aspect.hw.vdf_panel_raw[1]);
            changed = true;
        }
    }

    if (out_changed) {
        *out_changed = changed;
    }
}

static void observe_vdf_yuv_rect(void *vdf_self, const void *prm_buf, const char *src_tag)
{
    if (!vdf_self || !prm_buf || should_bypass_all()) {
        return;
    }
    uint16_t ch = *(const uint16_t *)((const uint8_t *)vdf_self + 0x24u);
    const uint8_t *p = (const uint8_t *)prm_buf;
    int16_t dst_x = *(const int16_t *)(p + 20u);
    int16_t dst_y = *(const int16_t *)(p + 22u);
    int16_t dst_w = *(const int16_t *)(p + 24u);
    int16_t dst_h = *(const int16_t *)(p + 26u);

    static uint32_t s_vdf_logs = 0u;
    if (s_vdf_logs < 32u) {
        s_vdf_logs++;
        zvp_logf("VdfCh(%u) %s: dst=(%d,%d,%d,%d) route=%u",
                 (unsigned)ch, src_tag ? src_tag : "?",
                 (int)dst_x, (int)dst_y, (int)dst_w, (int)dst_h, (unsigned)p[8]);
    }

    /* 主 LCD LiveView 通道为 41 (0x29)；仅在收到合理屏幕矩形时更新观测缓存 */
    if (ch == 41u &&
        dst_w >= 160 && dst_h >= 120 &&
        dst_x >= 0 && dst_y >= 0 &&
        (int32_t)dst_x + (int32_t)dst_w <= ZVP_SCREEN_WIDTH &&
        (int32_t)dst_y + (int32_t)dst_h <= ZVP_SCREEN_HEIGHT) {
        g_rt.pending_vdf_x = dst_x;
        g_rt.pending_vdf_y = dst_y;
        g_rt.pending_vdf_w = dst_w;
        g_rt.pending_vdf_h = dst_h;
        g_rt.pending_vdf_valid = true;
        __sync_synchronize();
        g_rt.aspect_hw_dirty = true;
    }
}

int _ZN17OBJAVBBCBASECLASS5VdfCh12setYUVLayoutERKN3VDF28VDF_PRM_INPUT_SET_YUV_LAYOUTE(void *self, const void *prm)
{
    static fn_vdf_set_yuv_t real_fn = NULL;
    fn_vdf_set_yuv_t fn = __atomic_load_n(&real_fn, __ATOMIC_ACQUIRE);
    if (!fn) {
        fn = (fn_vdf_set_yuv_t)dlsym(RTLD_NEXT, "_ZN17OBJAVBBCBASECLASS5VdfCh12setYUVLayoutERKN3VDF28VDF_PRM_INPUT_SET_YUV_LAYOUTE");
        if (fn) {
            __atomic_store_n(&real_fn, fn, __ATOMIC_RELEASE);
        }
    }
    int rc = fn ? fn(self, prm) : -1;
    if (rc == 0) {
        observe_vdf_yuv_rect(self, prm, "setYUV");
    }
    return rc;
}

int _ZN17OBJAVBBCBASECLASS5VdfCh12getYuvLayoutERKN3VDF28VDF_PRM_INPUT_GET_YUV_LAYOUTERNS1_33VDF_PRM_INPUT_GET_YUV_LAYOUT_COMPE(void *self, const void *req, void *comp)
{
    static fn_vdf_get_yuv_t real_fn = NULL;
    fn_vdf_get_yuv_t fn = __atomic_load_n(&real_fn, __ATOMIC_ACQUIRE);
    if (!fn) {
        fn = (fn_vdf_get_yuv_t)dlsym(RTLD_NEXT, "_ZN17OBJAVBBCBASECLASS5VdfCh12getYuvLayoutERKN3VDF28VDF_PRM_INPUT_GET_YUV_LAYOUTERNS1_33VDF_PRM_INPUT_GET_YUV_LAYOUT_COMPE");
        if (fn) {
            __atomic_store_n(&real_fn, fn, __ATOMIC_RELEASE);
        }
    }
    int rc = fn ? fn(self, req, comp) : -1;
    if (rc == 0) {
        observe_vdf_yuv_rect(self, comp, "getYUV");
    }
    return rc;
}

int _ZN17OBJAVBBCBASECLASS5VdfCh14getPanelAspectERN3VDF34VDF_PRM_DISP_GET_PANEL_ASPECT_COMPE(void *self, void *comp)
{
    static fn_vdf_get_panel_aspect_t real_fn = NULL;
    fn_vdf_get_panel_aspect_t fn = __atomic_load_n(&real_fn, __ATOMIC_ACQUIRE);
    if (!fn) {
        fn = (fn_vdf_get_panel_aspect_t)dlsym(RTLD_NEXT, "_ZN17OBJAVBBCBASECLASS5VdfCh14getPanelAspectERN3VDF34VDF_PRM_DISP_GET_PANEL_ASPECT_COMPE");
        if (fn) {
            __atomic_store_n(&real_fn, fn, __ATOMIC_RELEASE);
        }
    }
    int rc = fn ? fn(self, comp) : -1;
    if (rc == 0 && self && comp && !should_bypass_all()) {
        uint16_t ch = *(const uint16_t *)((const uint8_t *)self + 0x24u);
        const uint8_t *c = (const uint8_t *)comp;
        static uint32_t s_pa_logs = 0u;
        if (s_pa_logs < 8u) {
            s_pa_logs++;
            zvp_logf("VdfCh(%u) getPanelAspect: raw=[%u, %u]",
                     (unsigned)ch, (unsigned)c[8], (unsigned)c[9]);
        }
        if (ch == 41u) {
            g_rt.pending_panel_raw[0] = c[8];
            g_rt.pending_panel_raw[1] = c[9];
            g_rt.pending_panel_valid = true;
            __sync_synchronize();
            g_rt.aspect_hw_dirty = true;
        }
    }
    return rc;
}
