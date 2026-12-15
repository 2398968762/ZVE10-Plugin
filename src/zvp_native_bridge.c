#define _GNU_SOURCE
#include "zvp_runtime.h"
#include "hal/zvp_hal.h"
#include "zvp_color_blob.h"
#include "zvp_zplook_builtins.h"

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <unistd.h>

/* ============================================================================
 * 通用平台适配层
 * ========================================================================== */

int zvp_bridge_init_platform(zvp_wifi5g_platform_ops_t *out_wifi_ops,
                             zvp_gate_ops_t *out_gate_ops)
{
    if (out_wifi_ops) {
        out_wifi_ops->find_module_base = zvp_hal_find_module_base;
        out_wifi_ops->read_mem         = zvp_hal_read_mem;
        out_wifi_ops->write_mem        = zvp_hal_write_mem;
        out_wifi_ops->backup_read      = zvp_hal_backup_read;
        out_wifi_ops->backup_write     = zvp_hal_backup_write;
    }
    if (out_gate_ops) {
        out_gate_ops->get_mount_drives = zvp_hal_get_mount_drives;
        out_gate_ops->file_exists      = zvp_hal_file_exists;
        out_gate_ops->sleep_ms         = zvp_hal_sleep_ms;
    }
    return 0;
}

/* ============================================================================
 * 净室色彩引擎平台桥接 (viewUnified2 刷新 + YAP 颗粒 + dcv_psf 黑柔滤镜)
 * ========================================================================== */

static int lut_plat_refresh_preview(int8_t req_sharpness,
                                    int8_t *io_native_sharpness,
                                    zvp_lut_preview_info_t *out_info)
{
    zvp_lut_preview_info_t local;
    memset(&local, 0, sizeof(local));

    uintptr_t vb = zvp_hal_find_module_base("viewUnified2.so");
    if (!vb) {
        local.rc = -ENODEV;
        if (out_info) *out_info = local;
        return local.rc;
    }

    static const uint8_t k_sig_get[4]    = { 0x2du, 0xe9u, 0xf0u, 0x43u };
    static const uint8_t k_sig_submit[4] = { 0x2du, 0xe9u, 0xf0u, 0x41u };
    const void *p_get    = (const void *)(vb + 0x005C03F4u);
    const void *p_submit = (const void *)(vb + 0x005C0468u);
    if (memcmp(p_get, k_sig_get, 4u) != 0 || memcmp(p_submit, k_sig_submit, 4u) != 0) {
        local.rc = -EFAULT;
        zvp_logf("[lut] viewUnified2.so 签名校验失败 vb=0x%08x", (unsigned)vb);
        if (out_info) *out_info = local;
        return local.rc;
    }

    typedef int (*fn_get_stock_t)(uintptr_t, uintptr_t,
                                  int32_t *, int32_t *, int32_t *, int32_t *, int32_t *,
                                  int32_t, int32_t);
    typedef int (*fn_submit_t)(uintptr_t, uintptr_t,
                               int32_t, int32_t, int32_t, int32_t, int32_t);

    fn_get_stock_t fn_get    = (fn_get_stock_t)(vb + 0x005C03F5u);
    fn_submit_t    fn_submit = (fn_submit_t)(vb + 0x005C0469u);

    int32_t style = 0, box = 0, contrast = 0, saturation = 0, stock_sharp = 0;
    int rc = fn_get(0u, 0u, &style, &box, &contrast, &saturation, &stock_sharp, 0, 0);
    local.style = style;
    local.box = box;
    local.contrast = contrast;
    local.saturation = saturation;
    local.stock_sharpness = stock_sharp;

    static uint64_t s_last_err_log_ms = 0u;
    static int32_t  s_last_err_rc = 0x7fffffff;
    static uint64_t s_last_ok_log_ms = 0u;
    static int32_t  s_last_ok_rc = 0x7fffffff;
    uint64_t log_now = zvp_monotonic_ms();

    if (rc != 0 || (uint32_t)style > 19u) {
        local.rc = (rc != 0) ? rc : -EINVAL;
        if (local.rc != s_last_err_rc || log_now < s_last_err_log_ms ||
            (log_now - s_last_err_log_ms) >= 2000u) {
            s_last_err_rc = local.rc;
            s_last_err_log_ms = log_now;
            zvp_logf("[lut] preview get_stock failed rc=%d style=%d", rc, (int)style);
        }
        if (out_info) *out_info = local;
        return local.rc;
    }

    if (io_native_sharpness && zvp_lut_sharpness_valid(stock_sharp)) {
        *io_native_sharpness = (int8_t)stock_sharp;
    }

    int32_t eff_sharp = req_sharpness;
    if (eff_sharp == ZVP_LUT_SHARPNESS_NATIVE) {
        eff_sharp = stock_sharp;
    }
    if (eff_sharp < ZVP_LUT_SHARPNESS_MIN) eff_sharp = ZVP_LUT_SHARPNESS_MIN;
    if (eff_sharp > ZVP_LUT_SHARPNESS_MAX) eff_sharp = ZVP_LUT_SHARPNESS_MAX;
    local.applied_sharpness = eff_sharp;

    int src = fn_submit(0u, 0u, style, box, contrast, saturation, eff_sharp);
    local.rc = src;
    if (src != s_last_ok_rc || log_now < s_last_ok_log_ms ||
        (log_now - s_last_ok_log_ms) >= 2000u) {
        s_last_ok_rc = src;
        s_last_ok_log_ms = log_now;
        zvp_logf("[lut] preview submit rc=%d style=%d box=%d c=%d s=%d sharp=%d->%d",
                 src, (int)style, (int)box, (int)contrast, (int)saturation,
                 (int)stock_sharp, (int)eff_sharp);
    }
    if (out_info) *out_info = local;
    return src;
}

#define ZVP_YAP_BASE_PA         0x044aaaa6u
#define ZVP_YAP_BLOCK_SIZE      0x190u
#define ZVP_DCV_TARGET_PATH     "/usr/sabin/dcv_psf_table_still.bin"
#define ZVP_DCV_HEADER_BYTES    248u
#define ZVP_DCV_NUM_SLOTS       360u
#define ZVP_DCV_SLOT_WORDS      80u
#define ZVP_DCV_TOTAL_BYTES     (ZVP_DCV_HEADER_BYTES + ZVP_DCV_NUM_SLOTS * ZVP_DCV_SLOT_WORDS * 2u)
#define ZVP_DCV_TMP_NET_PATH    "/tmp_network/zvp_dcv_still.bin"
#define ZVP_DCV_TMP_FALLBACK    "/tmp/zvp_dcv_still.bin"

static pthread_mutex_t s_yap_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t s_dcv_lock = PTHREAD_MUTEX_INITIALIZER;
static bool s_dcv_header_cached = false;
static uint8_t s_dcv_header[ZVP_DCV_HEADER_BYTES];

typedef struct {
    uint16_t apgain;
    uint8_t  apc_mask[4];
    uint8_t  yld_base;
} zvp_yap_level_cfg_t;

/* 5 档胶片颗粒标定表（Lv 4 对应实机 A/B 验证通过的 Profile D 黄金基准） */
static const zvp_yap_level_cfg_t k_yap_levels[5] = {
    { 100u, { 0x08u, 0x10u, 0x08u, 0x10u }, 144u }, /* Lv 1: 轻柔微粒 */
    { 140u, { 0x10u, 0x18u, 0x10u, 0x18u }, 156u }, /* Lv 2: 细腻 */
    { 180u, { 0x14u, 0x20u, 0x14u, 0x20u }, 168u }, /* Lv 3: 均衡 */
    { 220u, { 0x18u, 0x24u, 0x18u, 0x24u }, 176u }, /* Lv 4: Profile D 实机标定 */
    { 256u, { 0x1eu, 0x2au, 0x1eu, 0x2au }, 192u }, /* Lv 5: 强颗粒 */
};

static bool check_repeated_le16(const uint8_t *buf, size_t count, uint16_t expected)
{
    uint8_t lo = (uint8_t)(expected & 0xFFu);
    uint8_t hi = (uint8_t)((expected >> 8) & 0xFFu);
    for (size_t i = 0u; i < count; i++) {
        if (buf[i * 2u] != lo || buf[i * 2u + 1u] != hi) {
            return false;
        }
    }
    return true;
}

static void fill_repeated_le16(uint8_t *buf, size_t count, uint16_t val)
{
    uint8_t lo = (uint8_t)(val & 0xFFu);
    uint8_t hi = (uint8_t)((val >> 8) & 0xFFu);
    for (size_t i = 0u; i < count; i++) {
        buf[i * 2u] = lo;
        buf[i * 2u + 1u] = hi;
    }
}

static bool verify_yap_signature(const uint8_t *b)
{
    if (b[0x26] != 0x01u || b[0x27] != 0x01u) return false; /* apc_lpf */
    if (b[0x2c] != 0x01u || b[0x2d] != 0x01u) return false; /* apc_mask tail */
    if (!check_repeated_le16(b + 0x0be, 11u, 0x0000u)) return false; /* yld_slope_l */
    if (!check_repeated_le16(b + 0x0e4, 11u, 0x0008u)) return false; /* yld_slope_h */
    if (!check_repeated_le16(b + 0x110, 11u, 0x0040u)) return false; /* yld_ofst_l */
    if (!check_repeated_le16(b + 0x13c, 11u, 0x00d5u)) return false; /* yld_sofst_h */
    if (!check_repeated_le16(b + 0x15c,  6u, 0x0001u)) return false; /* acmpm_6 */
    return true;
}

static int yap_write_region_verify(uint32_t offset, const void *data, size_t len)
{
    uint32_t pa = ZVP_YAP_BASE_PA + offset;
    int rc = zvp_hal_phys_write(pa, data, len);
    if (rc != 0) {
        return rc;
    }
    uint8_t rb[32];
    if (len > sizeof(rb)) {
        return -EINVAL;
    }
    rc = zvp_hal_phys_read(pa, rb, len);
    if (rc != 0) {
        return rc;
    }
    return (memcmp(rb, data, len) == 0) ? 0 : -EIO;
}

static int lut_plat_apply_yap_grain(uint8_t level)
{
    static const uint8_t k_orig_apc_mask[6]   = { 0x00u, 0x00u, 0x00u, 0x00u, 0x01u, 0x01u };
    static const uint8_t k_orig_coring_p0[22] = {
        0x02u, 0u, 0x02u, 0u, 0x02u, 0u, 0x03u, 0u, 0x04u, 0u, 0x04u, 0u,
        0x05u, 0u, 0x06u, 0u, 0x08u, 0u, 0x0cu, 0u, 0x0cu, 0u
    };
    static const uint8_t k_orig_coring_p12[4] = { 0x10u, 0u, 0x18u, 0u };

    if (level > 5u) {
        return -EINVAL;
    }

    pthread_mutex_lock(&s_yap_lock);

    uint8_t cur[ZVP_YAP_BLOCK_SIZE];
    int rc = zvp_hal_phys_read(ZVP_YAP_BASE_PA, cur, sizeof(cur));
    if (rc != 0) {
        zvp_logf("[lut] YAP phys_read 失败 rc=%d", rc);
        pthread_mutex_unlock(&s_yap_lock);
        return rc;
    }
    if (!verify_yap_signature(cur)) {
        zvp_logf("[lut] YAP 基线签名校验失败，拒绝写入 PA 0x%08x", (unsigned)ZVP_YAP_BASE_PA);
        pthread_mutex_unlock(&s_yap_lock);
        return -EFAULT;
    }

    uint8_t apgain[22];
    uint8_t apc_mask[6];
    uint8_t vcoring_p0[22];
    uint8_t vcoring_p12[4];
    uint8_t yld_base;
    uint8_t acmpp[12];

    if (level == 0u) {
        fill_repeated_le16(apgain, 11u, 0x0040u);
        memcpy(apc_mask, k_orig_apc_mask, sizeof(apc_mask));
        memcpy(vcoring_p0, k_orig_coring_p0, sizeof(vcoring_p0));
        memcpy(vcoring_p12, k_orig_coring_p12, sizeof(vcoring_p12));
        yld_base = 0x80u;
        fill_repeated_le16(acmpp, 6u, 0x0002u);
    } else {
        const zvp_yap_level_cfg_t *cfg = &k_yap_levels[level - 1u];
        fill_repeated_le16(apgain, 11u, cfg->apgain);
        memcpy(apc_mask, cfg->apc_mask, 4u);
        apc_mask[4] = 0x01u;
        apc_mask[5] = 0x01u;
        memset(vcoring_p0, 0, sizeof(vcoring_p0));
        memset(vcoring_p12, 0, sizeof(vcoring_p12));
        yld_base = cfg->yld_base;
        fill_repeated_le16(acmpp, 6u, 0x0001u);
    }

    struct {
        uint32_t off;
        const void *ptr;
        size_t len;
    } ops[8] = {
        { 0x000u, apgain,      sizeof(apgain)      },
        { 0x028u, apc_mask,    sizeof(apc_mask)    },
        { 0x03cu, vcoring_p0,  sizeof(vcoring_p0)  },
        { 0x06cu, vcoring_p12, sizeof(vcoring_p12) },
        { 0x07cu, vcoring_p0,  sizeof(vcoring_p0)  },
        { 0x0a0u, vcoring_p12, sizeof(vcoring_p12) },
        { 0x0b4u, &yld_base,   1u                  },
        { 0x17au, acmpp,       sizeof(acmpp)       },
    };

    bool wrote_any = false;
    for (size_t i = 0u; i < sizeof(ops) / sizeof(ops[0]); i++) {
        if (memcmp(cur + ops[i].off, ops[i].ptr, ops[i].len) != 0) {
            rc = yap_write_region_verify(ops[i].off, ops[i].ptr, ops[i].len);
            if (rc != 0) {
                zvp_logf("[lut] YAP write/verify off=0x%03x 失败 rc=%d", (unsigned)ops[i].off, rc);
                pthread_mutex_unlock(&s_yap_lock);
                return rc;
            }
            wrote_any = true;
        }
    }

    if (wrote_any) {
        zvp_logf("[lut] YAP grain level=%u 已生效", (unsigned)level);
    }
    pthread_mutex_unlock(&s_yap_lock);
    return 0;
}

static int write_all_fd(int fd, const uint8_t *buf, size_t len)
{
    size_t done = 0u;
    while (done < len) {
        ssize_t n = write(fd, buf + done, len - done);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -(errno > 0 ? errno : EIO);
        }
        if (n == 0) {
            return -EIO;
        }
        done += (size_t)n;
    }
    return 0;
}

static int dcv_ensure_stock_header_locked(void)
{
    if (s_dcv_header_cached) {
        return 0;
    }
    (void)umount2(ZVP_DCV_TARGET_PATH, MNT_DETACH);

    int fd = open(ZVP_DCV_TARGET_PATH, O_RDONLY);
    if (fd < 0) {
        return -(errno > 0 ? errno : ENOENT);
    }
    off_t sz = lseek(fd, 0, SEEK_END);
    if (sz != (off_t)ZVP_DCV_TOTAL_BYTES || lseek(fd, 0, SEEK_SET) != 0) {
        int err = (sz >= 0 && sz != (off_t)ZVP_DCV_TOTAL_BYTES) ? -EFAULT : -(errno > 0 ? errno : EIO);
        close(fd);
        return err;
    }
    size_t got = 0u;
    while (got < sizeof(s_dcv_header)) {
        ssize_t n = read(fd, s_dcv_header + got, sizeof(s_dcv_header) - got);
        if (n < 0) {
            if (errno == EINTR) continue;
            int err = -(errno > 0 ? errno : EIO);
            close(fd);
            return err;
        }
        if (n == 0) {
            close(fd);
            return -EIO;
        }
        got += (size_t)n;
    }
    close(fd);
    s_dcv_header_cached = true;
    return 0;
}

static int lut_plat_apply_dcv_mode(uint8_t mode)
{
    static const int16_t k_softmist_kernel[7][11] = {
        { 15,  31,  54,  81, 103,   112, 103,  81,  54,  31,  15 },
        { 23,  46,  81, 121, 154,   167, 154, 121,  81,  46,  23 },
        { 29,  59, 103, 154, 195,   212, 195, 154, 103,  59,  29 },
        { 31,  64, 112, 167, 212, -7150, 212, 167, 112,  64,  31 },
        { 29,  59, 103, 154, 195,   212, 195, 154, 103,  59,  29 },
        { 23,  46,  81, 121, 154,   167, 154, 121,  81,  46,  23 },
        { 15,  31,  54,  81, 103,   112, 103,  81,  54,  31,  15 },
    };

    if (mode > 2u) {
        return -EINVAL;
    }

    pthread_mutex_lock(&s_dcv_lock);

    if (mode == 0u) {
        if (umount2(ZVP_DCV_TARGET_PATH, MNT_DETACH) != 0 && errno != EINVAL && errno != ENOENT) {
            int err = -(errno > 0 ? errno : EIO);
            zvp_logf("[lut] dcv_psf umount2 失败 rc=%d", err);
            pthread_mutex_unlock(&s_dcv_lock);
            return err;
        }
        (void)unlink(ZVP_DCV_TMP_NET_PATH);
        (void)unlink(ZVP_DCV_TMP_FALLBACK);
        zvp_logf("[lut] dcv_psf 已恢复原厂");
        pthread_mutex_unlock(&s_dcv_lock);
        return 0;
    }

    int hrc = dcv_ensure_stock_header_locked();
    if (hrc != 0) {
        zvp_logf("[lut] dcv_psf 原厂文件头读取失败 rc=%d", hrc);
        pthread_mutex_unlock(&s_dcv_lock);
        return hrc;
    }

    uint8_t *blob = (uint8_t *)malloc(ZVP_DCV_TOTAL_BYTES);
    if (!blob) {
        pthread_mutex_unlock(&s_dcv_lock);
        return -ENOMEM;
    }
    memcpy(blob, s_dcv_header, ZVP_DCV_HEADER_BYTES);

    int16_t slot[ZVP_DCV_SLOT_WORDS];
    memset(slot, 0, sizeof(slot));
    if (mode == 1u) {
        slot[3 * 11 + 5] = 1920;
        slot[3 * 11 + 4] = -320;
        slot[3 * 11 + 6] = -320;
        slot[2 * 11 + 5] = -320;
        slot[4 * 11 + 5] = -320;
        slot[2 * 11 + 4] = -160;
        slot[2 * 11 + 6] = -160;
        slot[4 * 11 + 4] = -160;
        slot[4 * 11 + 6] = -160;
    } else {
        for (int r = 0; r < 7; r++) {
            for (int c = 0; c < 11; c++) {
                slot[r * 11 + c] = k_softmist_kernel[r][c];
            }
        }
    }

    uint8_t slot_le[ZVP_DCV_SLOT_WORDS * 2u];
    for (size_t i = 0u; i < ZVP_DCV_SLOT_WORDS; i++) {
        uint16_t u = (uint16_t)slot[i];
        slot_le[i * 2u]      = (uint8_t)(u & 0xFFu);
        slot_le[i * 2u + 1u] = (uint8_t)((u >> 8) & 0xFFu);
    }
    for (size_t s = 0u; s < ZVP_DCV_NUM_SLOTS; s++) {
        memcpy(blob + ZVP_DCV_HEADER_BYTES + s * sizeof(slot_le), slot_le, sizeof(slot_le));
    }

    const char *tmp_path = (access("/tmp_network", W_OK | X_OK) == 0)
                               ? ZVP_DCV_TMP_NET_PATH
                               : ZVP_DCV_TMP_FALLBACK;

    (void)umount2(ZVP_DCV_TARGET_PATH, MNT_DETACH);

    int fd = open(tmp_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        int err = -(errno > 0 ? errno : EIO);
        free(blob);
        zvp_logf("[lut] dcv_psf 创建临时表 %s 失败 rc=%d", tmp_path, err);
        pthread_mutex_unlock(&s_dcv_lock);
        return err;
    }
    int wrc = write_all_fd(fd, blob, ZVP_DCV_TOTAL_BYTES);
    if (wrc == 0 && fsync(fd) != 0) {
        wrc = -(errno > 0 ? errno : EIO);
    }
    if (close(fd) != 0 && wrc == 0) {
        wrc = -(errno > 0 ? errno : EIO);
    }
    free(blob);
    if (wrc != 0) {
        (void)unlink(tmp_path);
        zvp_logf("[lut] dcv_psf 写入失败 rc=%d", wrc);
        pthread_mutex_unlock(&s_dcv_lock);
        return wrc;
    }

    if (mount(tmp_path, ZVP_DCV_TARGET_PATH, NULL, MS_BIND, NULL) != 0) {
        int err = -(errno > 0 ? errno : EIO);
        (void)unlink(tmp_path);
        zvp_logf("[lut] dcv_psf bind mount 失败 rc=%d (%s -> %s)", err, tmp_path, ZVP_DCV_TARGET_PATH);
        pthread_mutex_unlock(&s_dcv_lock);
        return err;
    }

    zvp_logf("[lut] dcv_psf mode=%u 已挂载 (%s)", (unsigned)mode, tmp_path);
    pthread_mutex_unlock(&s_dcv_lock);
    return 0;
}

int zvp_bridge_init_lut_ops(zvp_lut_platform_ops_t *out_lut_ops)
{
    if (!out_lut_ops) {
        return -1;
    }
    memset(out_lut_ops, 0, sizeof(*out_lut_ops));
    out_lut_ops->phys_read           = zvp_hal_phys_read;
    out_lut_ops->phys_write          = zvp_hal_phys_write;
    out_lut_ops->read_file           = zvp_hal_read_file;
    out_lut_ops->atomic_write_file   = zvp_hal_atomic_write_file;
    out_lut_ops->refresh_preview     = lut_plat_refresh_preview;
    out_lut_ops->scan_sd_bundles     = zvp_hal_scan_sd_bundles;
    out_lut_ops->read_sd_file        = zvp_hal_read_sd_file;
    out_lut_ops->hook_blob_data      = g_zvp_color_hook_blob;
    out_lut_ops->hook_blob_len       = ZVP_COLOR_BLOB_SIZE;
    out_lut_ops->default_bundle_data   = g_zvp_zplook_default_blob;
    out_lut_ops->default_bundle_len    = G_ZVP_ZPLOOK_DEFAULT_BLOB_SIZE;
    out_lut_ops->legacy_v1_bundle_data = g_zvp_zplook_legacy_v1_blob;
    out_lut_ops->legacy_v1_bundle_len  = G_ZVP_ZPLOOK_LEGACY_V1_BLOB_SIZE;
    out_lut_ops->remove_file         = zvp_hal_remove_file;
    out_lut_ops->apply_yap_grain     = lut_plat_apply_yap_grain;
    out_lut_ops->apply_dcv_mode      = lut_plat_apply_dcv_mode;
    return 0;
}

/* ============================================================================
 * 监视器亮度适配层 (viewUnified2.so Model 6 + CmnViewCacheMgrSetSave + Backup_sync_all)
 * ========================================================================== */

static int cal_get_bright_level(uint8_t *out_level)
{
    if (!out_level) {
        return -EINVAL;
    }
    int outdoor = 0;
    bool outdoor_ok = zvp_hal_model_query_int(ZVP_SONY_MODEL_DISPLAY,
                                              ZVP_SONY_INFO_OUTDOOR_BRIGHT,
                                              ZVP_SONY_PKEY_OUTDOOR_AUTO, &outdoor);
    int manual = -1;
    bool manual_ok = zvp_hal_model_query_int(ZVP_SONY_MODEL_DISPLAY,
                                             ZVP_SONY_INFO_MANUAL_BRIGHT,
                                             ZVP_SONY_PKEY_MANUAL_LEVEL, &manual);
    int auto_br = 0;
    bool auto_ok = zvp_hal_model_query_int(ZVP_SONY_MODEL_DISPLAY,
                                           ZVP_SONY_INFO_AUTO_BRIGHT,
                                           ZVP_SONY_PKEY_OUTDOOR_AUTO, &auto_br);

    static bool s_logged_once = false;
    static int  s_prev_outdoor = -99, s_prev_manual = -99, s_prev_auto = -99;
    if (!s_logged_once || outdoor != s_prev_outdoor || manual != s_prev_manual || auto_br != s_prev_auto) {
        s_logged_once = true;
        s_prev_outdoor = outdoor;
        s_prev_manual = manual;
        s_prev_auto = auto_br;
        zvp_logf("[cal_br] get -> outdoor(31)=%d(ok=%d) manual(10)=%d(ok=%d) auto(11)=%d(ok=%d)",
                 outdoor, outdoor_ok ? 1 : 0,
                 manual, manual_ok ? 1 : 0,
                 auto_br, auto_ok ? 1 : 0);
    }

    if (outdoor_ok && outdoor != 0) {
        *out_level = (uint8_t)ZVP_CAL_BRIGHT_SUNNY;
        return 0;
    }
    if (manual_ok && manual >= 0 && manual <= 4) {
        *out_level = (uint8_t)manual;
        return 0;
    }
    return -EIO;
}

static int cal_set_bright_level(uint8_t level)
{
    if (level >= ZVP_CAL_BRIGHT_COUNT) {
        return -EINVAL;
    }
    int rc = 0;
    int rc1 = 0, rc2 = 0, rc3 = 0;
    if (level == ZVP_CAL_BRIGHT_SUNNY) {
        zvp_hal_cache_update_i(ZVP_SONY_CACHE_ITEM_MODE, 2);
        rc1 = zvp_hal_model_exec_display_int(ZVP_SONY_EXEC_AUTO_BRIGHT,
                                             ZVP_SONY_INFO_AUTO_BRIGHT,
                                             ZVP_SONY_INFO_OUTDOOR_BRIGHT,
                                             ZVP_SONY_PKEY_OUTDOOR_AUTO, 0);
        if (rc1 == 0) {
            rc2 = zvp_hal_model_exec_display_int(ZVP_SONY_EXEC_OUTDOOR_BRIGHT,
                                                 ZVP_SONY_INFO_OUTDOOR_BRIGHT,
                                                 ZVP_SONY_INFO_AUTO_BRIGHT,
                                                 ZVP_SONY_PKEY_OUTDOOR_AUTO, 1);
            rc = rc2;
        } else {
            rc = rc1;
        }
    } else {
        zvp_hal_cache_update_i(ZVP_SONY_CACHE_ITEM_MODE, 1);
        zvp_hal_cache_update_i(ZVP_SONY_CACHE_ITEM_LEVEL, 3 + (int)level);
        /* 先清晴朗与自动标志再下发手动档位，确保 PanelBL 执行并将新档位写入 Backup 0x01070055 */
        rc1 = zvp_hal_model_exec_display_int(ZVP_SONY_EXEC_OUTDOOR_BRIGHT,
                                             ZVP_SONY_INFO_OUTDOOR_BRIGHT,
                                             ZVP_SONY_INFO_AUTO_BRIGHT,
                                             ZVP_SONY_PKEY_OUTDOOR_AUTO, 0);
        rc2 = zvp_hal_model_exec_display_int(ZVP_SONY_EXEC_AUTO_BRIGHT,
                                             ZVP_SONY_INFO_AUTO_BRIGHT,
                                             ZVP_SONY_INFO_OUTDOOR_BRIGHT,
                                             ZVP_SONY_PKEY_OUTDOOR_AUTO, 0);
        rc3 = zvp_hal_model_exec_display_int(ZVP_SONY_EXEC_MANUAL_BRIGHT,
                                             ZVP_SONY_INFO_MANUAL_BRIGHT,
                                             -1,
                                             ZVP_SONY_PKEY_MANUAL_LEVEL, (int)level);
        rc = (rc3 != 0) ? rc3 : ((rc1 != 0) ? rc1 : rc2);
    }

    zvp_logf("[cal_br] set(%u) queued rcs=(%d,%d,%d)", (unsigned)level, rc1, rc2, rc3);
    return rc;
}

static int cal_sync_hw_backup(void)
{
    int sync_rc = zvp_hal_backup_sync_all();
    zvp_logf("[cal_br] Backup_sync_all rc=%d", sync_rc);
    return sync_rc;
}

int zvp_bridge_init_color_cal_ops(zvp_color_cal_platform_ops_t *out_ops)
{
    if (!out_ops) {
        return -1;
    }
    memset(out_ops, 0, sizeof(*out_ops));
    out_ops->phys_read         = zvp_hal_phys_read;
    out_ops->phys_write        = zvp_hal_phys_write;
    out_ops->read_file         = zvp_hal_read_file;
    out_ops->atomic_write_file = zvp_hal_atomic_write_file;
    out_ops->remove_file       = zvp_hal_remove_file;
    out_ops->get_bright_level  = cal_get_bright_level;
    out_ops->set_bright_level  = cal_set_bright_level;
    out_ops->sync_hw_backup    = cal_sync_hw_backup;
    return 0;
}

int zvp_bridge_init_menu_touch_ops(zvp_menu_touch_ops_t *out_ops)
{
    if (!out_ops) {
        return -1;
    }
    memset(out_ops, 0, sizeof(*out_ops));
    out_ops->find_module_base = zvp_hal_find_module_base;
    out_ops->read_mem         = zvp_hal_read_mem;
    out_ops->write_mem        = zvp_hal_write_mem;
    out_ops->should_handle_fn = zvp_runtime_should_handle_native_touch;
    return 0;
}

int zvp_bridge_init_hires_ops(zvp_hires_platform_ops_t *out_ops)
{
    if (!out_ops) {
        return -1;
    }
    memset(out_ops, 0, sizeof(*out_ops));
    out_ops->phys_read        = zvp_hal_phys_read;
    out_ops->phys_write       = zvp_hal_phys_write;
    out_ops->find_module_base = zvp_hal_find_module_base;
    out_ops->read_mem         = zvp_hal_read_mem;
    out_ops->write_mem        = zvp_hal_write_mem;
    out_ops->is_bypassed      = zvp_runtime_is_bypassed;
    out_ops->log_msg          = zvp_hal_log_msg;
    return 0;
}

/* ============================================================================
 * 高采 / 全幅合并采样 1080p 录制规格自动同步与快照还原
 * ========================================================================== */

#define ZVP_BKID_MV_TV_SYS       0x010704FDu
#define ZVP_BKID_MV_FMT_MAIN     0x01070087u
#define ZVP_BKID_MV_FMT_SPEC     0x01071452u
#define ZVP_BKID_MV_SZ           0x01070CA0u
#define ZVP_BKID_MV_REC_SPEC_4K  0x01071454u
#define ZVP_BKID_MV_REC_SPEC_HD  0x01071455u
#define ZVP_BKID_MV_4K_FPS_PRI   0x01071459u
#define ZVP_BKID_MV_4K_FPS_SEC   0x01070CD9u
#define ZVP_BKID_MV_HD_FPS_PRI   0x01071469u
#define ZVP_BKID_MV_HD_FPS_SEC   0x01071468u

typedef struct {
    uint32_t bkid;
    uint16_t cache_item_id;
    bool     non_mr_only;
} zvp_movie_bk_desc_t;

typedef struct {
    uint32_t bkid;
    uint16_t cache_item_id;
    uint8_t  val;
    bool     non_mr_only;
} zvp_movie_bk_entry_t;

static const zvp_movie_bk_desc_t k_movie_bk_desc[] = {
    { 0x01070087u, 0x03A3u, false },
    { 0x01071452u, 0x016Cu, true  },
    { 0x01071459u, 0x03AFu, false },
    { 0x01070CD9u, 0x018Cu, false },
    { 0x01071469u, 0x0182u, false },
    { 0x01071468u, 0x0183u, false },
    { 0x01070C9Eu, 0x0184u, false },
    { 0x01070C9Au, 0x0185u, false },
    { 0x01070C9Cu, 0x0186u, false },
    { 0x01070C98u, 0x0187u, false },
    { 0x01070C96u, 0x0188u, false },
    { 0x01070CA0u, 0x0189u, false },
    { 0x0107119Du, 0x018Au, false },
    { 0x010709C6u, 0x0074u, false },
    { 0x01071454u, 0x018Du, true  },
    { 0x01071455u, 0x018Bu, true  },
    { 0x010714B4u, 0x0172u, true  },
};

#define ZVP_MOVIE_SNAP_CNT (sizeof(k_movie_bk_desc) / sizeof(k_movie_bk_desc[0]))
static bool    s_movie_orig_captured = false;
static uint8_t s_movie_orig_vals[ZVP_MOVIE_SNAP_CNT];
static bool    s_movie_orig_valid[ZVP_MOVIE_SNAP_CNT];

static bool movie_read_u8(uint32_t bkid, bool non_mr_only, uint8_t *out_val)
{
    if (!out_val) return false;
    uint32_t tmp = 0u;
    int rc = non_mr_only ? zvp_hal_bkup_read((int)bkid, &tmp)
                         : zvp_hal_mwrap_bk_read((int)bkid, &tmp);
    *out_val = (uint8_t)(tmp & 0xFFu);
    return rc == 0;
}

static int movie_write_entry(uint32_t bkid, uint16_t cache_item_id, uint8_t val, bool non_mr_only, bool is_mr)
{
    if (non_mr_only && is_mr) {
        return 0;
    }
    uint32_t tmp = (uint32_t)val;
    int rc = non_mr_only ? zvp_hal_bkup_write((int)bkid, &tmp)
                         : zvp_hal_mwrap_bk_write((int)bkid, &tmp);
    if (cache_item_id != 0u) {
        zvp_hal_cache_update_i((int)cache_item_id, (int)val);
    }
    uint8_t rb = 0u;
    if (!movie_read_u8(bkid, non_mr_only, &rb) || rb != val) {
        zvp_logf("[movie_sync] verify fail bkid=0x%08x want=%u got=%u rc=%d",
                 (unsigned)bkid, (unsigned)val, (unsigned)rb, rc);
        return -EIO;
    }
    return 0;
}

static void movie_capture_orig_snapshot(void)
{
    if (s_movie_orig_captured) {
        return;
    }
    for (size_t i = 0; i < ZVP_MOVIE_SNAP_CNT; ++i) {
        uint8_t v = 0u;
        s_movie_orig_valid[i] = movie_read_u8(k_movie_bk_desc[i].bkid, k_movie_bk_desc[i].non_mr_only, &v);
        s_movie_orig_vals[i] = v;
    }
    s_movie_orig_captured = true;
    zvp_logf("[movie_sync] orig snapshot: fmt=%u spec52=%u sz=%u 4k=%u/%u/%u hd=%u/%u/%u",
             (unsigned)s_movie_orig_vals[0], (unsigned)s_movie_orig_vals[1], (unsigned)s_movie_orig_vals[11],
             (unsigned)s_movie_orig_vals[2], (unsigned)s_movie_orig_vals[3], (unsigned)s_movie_orig_vals[14],
             (unsigned)s_movie_orig_vals[4], (unsigned)s_movie_orig_vals[5], (unsigned)s_movie_orig_vals[15]);
}

static bool movie_already_at_spec(zvp_movie_spec_t spec, bool is_mr)
{
    uint8_t fmt = 0u, sz = 0u, sp52 = 0u;
    if (!movie_read_u8(ZVP_BKID_MV_FMT_MAIN, false, &fmt) ||
        !movie_read_u8(ZVP_BKID_MV_SZ, false, &sz)) {
        return false;
    }
    if (fmt != 9u) {
        return false;
    }
    if (spec == ZVP_MOVIE_SPEC_4K_30P) {
        uint8_t p4k = 0u, s4k = 0u, r54 = 0u;
        if (sz != 4u) return false;
        if (!is_mr && (!movie_read_u8(ZVP_BKID_MV_FMT_SPEC, true, &sp52) || sp52 != 11u)) return false;
        if (!movie_read_u8(ZVP_BKID_MV_4K_FPS_PRI, false, &p4k) || p4k != 14u) return false;
        if (!movie_read_u8(ZVP_BKID_MV_4K_FPS_SEC, false, &s4k) || s4k != 2u) return false;
        if (!is_mr && (!movie_read_u8(ZVP_BKID_MV_REC_SPEC_4K, true, &r54) || r54 != 14u)) return false;
        return true;
    }
    if (spec == ZVP_MOVIE_SPEC_HD_24P || spec == ZVP_MOVIE_SPEC_HD_30P) {
        uint8_t want_sl = (spec == ZVP_MOVIE_SPEC_HD_24P) ? 3u : 2u;
        uint8_t want_r55 = (spec == ZVP_MOVIE_SPEC_HD_24P) ? 2u : 1u;
        uint8_t phd = 0u, shd = 0u, r55 = 0u;
        if (sz != 0u) return false;
        if (!is_mr && (!movie_read_u8(ZVP_BKID_MV_FMT_SPEC, true, &sp52) || sp52 != 10u)) return false;
        if (!movie_read_u8(ZVP_BKID_MV_HD_FPS_PRI, false, &phd) || phd != 10u) return false;
        if (!movie_read_u8(ZVP_BKID_MV_HD_FPS_SEC, false, &shd) || shd != want_sl) return false;
        if (!is_mr && (!movie_read_u8(ZVP_BKID_MV_REC_SPEC_HD, true, &r55) || r55 != want_r55)) return false;
        return true;
    }
    return false;
}

int zvp_bridge_sync_movie_rec_preset(zvp_movie_spec_t spec)
{
    if (spec == ZVP_MOVIE_SPEC_STOCK) {
        return zvp_bridge_restore_movie_rec_snapshot();
    }
    if (spec < ZVP_MOVIE_SPEC_4K_30P || spec > ZVP_MOVIE_SPEC_HD_30P) {
        return -EINVAL;
    }
    if (zvp_hal_is_movie_recording()) {
        zvp_logf("[movie_sync] skip spec=%u: camera is recording", (unsigned)spec);
        return -EBUSY;
    }

    movie_capture_orig_snapshot();

    uint8_t tv_sys = 0u;
    if (!movie_read_u8(ZVP_BKID_MV_TV_SYS, true, &tv_sys) && !s_movie_orig_captured) {
        return -ENOSYS;
    }
    bool is_ntsc = (tv_sys == 1u);
    bool is_mr   = zvp_hal_is_mr_mode();

    if (movie_already_at_spec(spec, is_mr)) {
        zvp_logf("[movie_sync] already matched spec=%u (%s, mr=%d)",
                 (unsigned)spec, is_ntsc ? "NTSC" : "PAL", is_mr ? 1 : 0);
        return 0;
    }

    static const zvp_movie_bk_entry_t k_4k_30p_tbl[] = {
        { 0x01070087u, 0x03A3u, 9u,  false },
        { 0x01071452u, 0x016Cu, 11u, true  },
        { 0x01071459u, 0x03AFu, 14u, false },
        { 0x01070CD9u, 0x018Cu, 2u,  false },
        { 0x01070C9Eu, 0x0184u, 14u, false },
        { 0x01070C9Au, 0x0185u, 2u,  false },
        { 0x01070C9Cu, 0x0186u, 6u,  false },
        { 0x01070C98u, 0x0187u, 1u,  false },
        { 0x01070C96u, 0x0188u, 1u,  false },
        { 0x01070CA0u, 0x0189u, 4u,  false },
        { 0x0107119Du, 0x018Au, 0u,  false },
        { 0x010709C6u, 0x0074u, 0u,  false },
        { 0x01071454u, 0x018Du, 14u, true  },
    };
    const uint8_t hd_sl  = (spec == ZVP_MOVIE_SPEC_HD_24P) ? 3u : 2u;
    const uint8_t hd_r55 = (spec == ZVP_MOVIE_SPEC_HD_24P) ? 2u : 1u;
    const zvp_movie_bk_entry_t k_hd_tbl[] = {
        { 0x01070087u, 0x03A3u, 9u,     false },
        { 0x01071452u, 0x016Cu, 10u,    true  },
        { 0x01071469u, 0x0182u, 10u,    false },
        { 0x01071468u, 0x0183u, hd_sl,  false },
        { 0x01070C9Eu, 0x0184u, 10u,    false },
        { 0x01070C9Au, 0x0185u, hd_sl,  false },
        { 0x01070C9Cu, 0x0186u, 1u,     false },
        { 0x01070C98u, 0x0187u, 1u,     false },
        { 0x01070C96u, 0x0188u, 1u,     false },
        { 0x01070CA0u, 0x0189u, 0u,     false },
        { 0x0107119Du, 0x018Au, 0u,     false },
        { 0x010709C6u, 0x0074u, 0u,     false },
        { 0x01071455u, 0x018Bu, hd_r55, true  },
        { 0x010714B4u, 0x0172u, 0u,     true  },
    };

    const zvp_movie_bk_entry_t *tbl = (spec == ZVP_MOVIE_SPEC_4K_30P) ? k_4k_30p_tbl : k_hd_tbl;
    size_t count = (spec == ZVP_MOVIE_SPEC_4K_30P) ? (sizeof(k_4k_30p_tbl) / sizeof(k_4k_30p_tbl[0]))
                                                   : (sizeof(k_hd_tbl) / sizeof(k_hd_tbl[0]));
    int last_err = 0;
    for (size_t i = 0; i < count; ++i) {
        int wrc = movie_write_entry(tbl[i].bkid, tbl[i].cache_item_id, tbl[i].val, tbl[i].non_mr_only, is_mr);
        if (wrc != 0 && last_err == 0) {
            last_err = wrc;
        }
    }
    zvp_logf("[movie_sync] switched spec=%u (%s, mr=%d) rc=%d",
             (unsigned)spec, is_ntsc ? "NTSC" : "PAL", is_mr ? 1 : 0, last_err);
    return last_err;
}

int zvp_bridge_restore_movie_rec_snapshot(void)
{
    if (!s_movie_orig_captured) {
        return 0;
    }
    if (zvp_hal_is_movie_recording()) {
        zvp_logf("[movie_sync] skip restore: camera is recording");
        return -EBUSY;
    }
    bool is_mr = zvp_hal_is_mr_mode();
    int last_err = 0;
    for (size_t i = 0; i < ZVP_MOVIE_SNAP_CNT; ++i) {
        if (!s_movie_orig_valid[i]) {
            continue;
        }
        int wrc = movie_write_entry(k_movie_bk_desc[i].bkid,
                                    k_movie_bk_desc[i].cache_item_id,
                                    s_movie_orig_vals[i],
                                    k_movie_bk_desc[i].non_mr_only,
                                    is_mr);
        if (wrc != 0 && last_err == 0) {
            last_err = wrc;
        }
    }
    if (last_err == 0) {
        s_movie_orig_captured = false;
    }
    zvp_logf("[movie_sync] restored orig snapshot (mr=%d) rc=%d", is_mr ? 1 : 0, last_err);
    return last_err;
}

int zvp_bridge_init_opengate_ops(zvp_opengate_platform_ops_t *out_ops)
{
    if (!out_ops) {
        return -1;
    }
    memset(out_ops, 0, sizeof(*out_ops));
    out_ops->phys_read  = zvp_hal_phys_read;
    out_ops->phys_write = zvp_hal_phys_write;
    return 0;
}

/* ============================================================================
 * 安全快门焦距探测与对焦包围原生桥接
 * ========================================================================== */

#if ZVP_FEAT_SAFETY_SHUTTER || ZVP_FEAT_FOCUS_BRACKET
#if !defined(ZVP_HOST_TEST)
static bool safety_calc_focal_x10(uint32_t numer, uint32_t denom, uint32_t *out_fx10)
{
    if (numer == 0u || denom == 0u || !out_fx10) {
        return false;
    }
    uint32_t fx10 = (uint32_t)(((uint64_t)numer * 10ULL + (uint64_t)(denom / 2u)) /
                               (uint64_t)denom);
    /* 拦截异常瞬态伪读数（如 2.4mm -> fx10=24），E 卡口电子镜头至少 >= 4.0mm */
    if (fx10 < 40u || fx10 > 99990u) {
        return false;
    }
    *out_fx10 = fx10;
    return true;
}
#endif

static int safety_read_lens_focal(uint32_t *out_focal_x10, bool *out_has_electronic)
{
    if (!out_focal_x10 || !out_has_electronic) {
        return -1;
    }
    *out_focal_x10 = 0u;
    *out_has_electronic = false;

#if defined(ZVP_HOST_TEST)
    return 0;
#else
    if (!zvp_hal_sony_ensure_syms()) {
        return -1;
    }
    bool has_widget = zvp_hal_has_widget_get_info();
    bool has_model  = zvp_hal_has_model_get_info();
    if (!has_widget && !has_model) {
        return -1;
    }

    int rec_models[4] = { 0, 0x0F, 0x5A, 0x22 };
    size_t rec_cnt = 0u;
    int cur_id = zvp_hal_still_rec_model_id();
    if (cur_id > 0) {
        rec_models[rec_cnt++] = cur_id;
    }
    static const int k_fallback_models[3] = { 0x0F, 0x5A, 0x22 };
    for (size_t i = 0u; i < 3u; i++) {
        bool dup = false;
        for (size_t j = 0u; j < rec_cnt; j++) {
            if (rec_models[j] == k_fallback_models[i]) {
                dup = true;
                break;
            }
        }
        if (!dup && rec_cnt < 4u) {
            rec_models[rec_cnt++] = k_fallback_models[i];
        }
    }

    int hit_rc = 0;
    int hit_mid = 0;
    int hit_info = 0;
    int hit_via = 0;
    void *hit_p = NULL;
    void *hit_obj = NULL;
    uint8_t hit_valid = 0u;
    uint32_t hit_num = 0u;
    uint32_t hit_den = 0u;
    int got = 0;

    static uint32_t s_cand_logs = 0u;
    /* 仅查询实时取景 ModelCamera/ACT_BarZoom_C (mid=0x0B info=0x8F key=0x3CE/0x3CF)，
     * 禁用 info=0xCC（会在 0x8F 瞬态归零时返回 num=24, den=10 伪焦距 2.4mm）。 */
    for (int pass = 0; pass < 2 && !got; pass++) {
        if ((pass == 0 && !has_widget) || (pass == 1 && !has_model)) {
            continue;
        }
        int rc = 0;
        uint32_t num = 0u;
        uint32_t den = 0u;
        if (zvp_hal_model_query_int_via(pass == 0, ZVP_SONY_MODEL_ZOOMBAR_REC,
                                        ZVP_SONY_INFO_BARZOOM_C_REC,
                                        ZVP_SONY_PKEY_BARZOOM_C_NUMER,
                                        ZVP_SONY_PKEY_BARZOOM_C_DENOM,
                                        &rc, &num, &den) &&
            safety_calc_focal_x10(num, den, out_focal_x10)) {
            *out_has_electronic = true;
            got = 1;
        }
        if (!got && rc != 0 && s_cand_logs < 12u) {
            s_cand_logs++;
            zvp_logf("[safety] lens cand: via=%d mid=0x0B info=0x%X rc=%d num=%u den=%u",
                     pass + 1, ZVP_SONY_INFO_BARZOOM_C_REC, rc, num, den);
        }
        if (got || (rc != 0 && hit_rc == 0)) {
            hit_rc = rc;
            hit_mid = ZVP_SONY_MODEL_ZOOMBAR_REC;
            hit_info = ZVP_SONY_INFO_BARZOOM_C_REC;
            hit_via = pass + 1;
            hit_p = NULL;
            hit_obj = NULL;
            hit_valid = got ? 1u : 0u;
            hit_num = num;
            hit_den = den;
        }
    }

    /* 次选查询 ACT_FocalLength (info=0x53 key=0x24F) */
    for (size_t i = 0u; i < rec_cnt && !got; i++) {
        int mid = rec_models[i];
        for (int pass = 0; pass < 2 && !got; pass++) {
            if ((pass == 0 && !has_widget) || (pass == 1 && !has_model)) {
                continue;
            }
            int rc = 0;
            void *p = NULL;
            void *obj = NULL;
            uint8_t v = 0u;
            uint32_t num = 0u;
            uint32_t den = 0u;
            if (zvp_hal_model_query_focal_obj(pass == 0, mid, ZVP_SONY_INFO_FOCAL_REC,
                                              ZVP_SONY_PKEY_FOCAL_REC,
                                              &rc, &p, &obj, &v, &num, &den) &&
                safety_calc_focal_x10(num, den, out_focal_x10)) {
                *out_has_electronic = true;
                got = 1;
            }
            if (!got && rc != 0 && s_cand_logs < 12u) {
                s_cand_logs++;
                zvp_logf("[safety] lens cand: via=%d mid=0x%X info=0x53 rc=%d p=%p obj=%p v=%u num=%u den=%u",
                         pass + 1, mid, rc, p, obj, (unsigned)v, num, den);
            }
            if (got || (rc != 0 && hit_rc == 0)) {
                hit_rc = rc;
                hit_mid = mid;
                hit_info = ZVP_SONY_INFO_FOCAL_REC;
                hit_via = pass + 1;
                hit_p = p;
                hit_obj = obj;
                hit_valid = v;
                hit_num = num;
                hit_den = den;
            }
        }
    }

    if (!got && has_widget) {
        int rc = 0;
        void *p = NULL;
        void *obj = NULL;
        uint8_t v = 0u;
        uint32_t num = 0u;
        uint32_t den = 0u;
        if (zvp_hal_model_query_focal_obj(true, ZVP_SONY_MODEL_FOCAL_PB, ZVP_SONY_INFO_FOCAL_PB,
                                          ZVP_SONY_PKEY_FOCAL_PB,
                                          &rc, &p, &obj, &v, &num, &den) &&
            v != 0u && safety_calc_focal_x10(num, den, out_focal_x10)) {
            *out_has_electronic = true;
            got = 1;
        }
        if (got || (rc != 0 && hit_rc == 0)) {
            hit_rc = rc;
            hit_mid = ZVP_SONY_MODEL_FOCAL_PB;
            hit_info = ZVP_SONY_INFO_FOCAL_PB;
            hit_via = 1;
            hit_p = p;
            hit_obj = obj;
            hit_valid = v;
            hit_num = num;
            hit_den = den;
        }
    }

    /* 防抖缓存：切换界面或休眠瞬态若 ViewManager 暂返回 rc=0，不丢弃已识电子焦距；仅连续实测无触点 >=4 次才复位 */
    static bool s_cached_elec = false;
    static uint32_t s_cached_fx10 = 0u;
    static uint32_t s_miss_streak = 0u;
    if (got && *out_has_electronic && *out_focal_x10 > 0u) {
        s_cached_elec = true;
        s_cached_fx10 = *out_focal_x10;
        s_miss_streak = 0u;
    } else if (s_cached_elec) {
        if (hit_rc == 0) {
            *out_has_electronic = true;
            *out_focal_x10 = s_cached_fx10;
        } else {
            s_miss_streak++;
            if (s_miss_streak < 4u) {
                *out_has_electronic = true;
                *out_focal_x10 = s_cached_fx10;
            } else {
                s_cached_elec = false;
                s_cached_fx10 = 0u;
            }
        }
    }

    static bool s_logged_once = false;
    static bool s_last_elec = false;
    static int s_last_rc = -1;
    static uint32_t s_last_fx10 = 0u;
    static uint32_t s_obj_dump_logs = 0u;
    bool state_changed = (!s_logged_once || s_last_elec != *out_has_electronic ||
                          s_last_fx10 != *out_focal_x10 || s_last_rc != hit_rc);
    if (state_changed) {
        s_logged_once = true;
        s_last_elec = *out_has_electronic;
        s_last_rc = hit_rc;
        s_last_fx10 = *out_focal_x10;
        zvp_logf("[safety] lens probe: via=%d mid=0x%X info=0x%X rc=%d p=%p obj=%p v=%u num=%u den=%u -> elec=%d fx10=%u",
                 hit_via, hit_mid, hit_info, hit_rc, hit_p, hit_obj,
                 (unsigned)hit_valid, hit_num, hit_den,
                 *out_has_electronic ? 1 : 0, *out_focal_x10);
        if (!got && hit_obj && (uintptr_t)hit_obj >= 0x10000u && s_obj_dump_logs < 4u) {
            s_obj_dump_logs++;
            uint32_t w[20];
            memcpy(w, hit_obj, sizeof(w));
            zvp_logf("[safety] lens obj[00..24]: %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X",
                     w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9]);
            zvp_logf("[safety] lens obj[28..4C]: %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X",
                     w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19]);
        }
    }

    return 0;
#endif
}
#endif /* ZVP_FEAT_SAFETY_SHUTTER || ZVP_FEAT_FOCUS_BRACKET */

#if ZVP_FEAT_SAFETY_SHUTTER
int zvp_bridge_init_safety_ops(zvp_safety_platform_ops_t *out_ops)
{
    if (!out_ops) {
        return -1;
    }
    memset(out_ops, 0, sizeof(*out_ops));
    out_ops->phys_read       = zvp_hal_phys_read;
    out_ops->phys_write      = zvp_hal_phys_write;
    out_ops->read_lens_focal = safety_read_lens_focal;
    out_ops->log_msg         = zvp_hal_log_msg;
    return 0;
}
#endif

#if (ZVP_FEAT_FOCUS_BRACKET || ZVP_FEAT_FILM_BRACKET) && !defined(ZVP_HOST_TEST)
/* 公共 BT 遥控快门桥接（ModelStillRec 7/8 直调）：对焦包围与胶片包围共用，
 * 避免重复实现两套快门触发代码。s2_down=true 按下 S2，is_release_edge=true 释放。 */
static int fb_remote_shutter_exec(bool s2_down, bool is_release_edge)
{
    zvp_runtime_set_virtual_shutter(false, false);
    int mid = zvp_hal_still_rec_model_id();
    int native_rc = 0;
    if (is_release_edge) {
        const unsigned long keys[2] = { ZVP_SONY_PKEY_REMOTE_ACT, ZVP_SONY_PKEY_REMOTE_OPT };
        const int vals[2] = { 4, 0 };
        int rc = zvp_hal_model_exec_ints(true, mid, ZVP_SONY_EXEC_REMOTE_REL, 2u, keys, vals, &native_rc);
        zvp_logf("[fb] stopCapture(mid=%d,8,act=4) native_rc=%d rc=%d", mid, native_rc, rc);
        return rc;
    }
    if (s2_down) {
        const unsigned long keys[2] = { ZVP_SONY_PKEY_REMOTE_ACT, ZVP_SONY_PKEY_REMOTE_OPT };
        const int vals[2] = { 4, 0 };
        int rc = zvp_hal_model_exec_ints(true, mid, ZVP_SONY_EXEC_REMOTE_CAP, 2u, keys, vals, &native_rc);
        zvp_logf("[fb] startStillCaptureBT(mid=%d,7,act=4) native_rc=%d rc=%d", mid, native_rc, rc);
        return rc;
    }
    int cap_st = -1;
    bool st_ok = zvp_hal_model_query_int(mid, 0x5A, 0x25Du, &cap_st);
    zvp_logf("[fb] modelS1 precheck mid=%d capStatus=%d(ok=%d)", mid, cap_st, st_ok ? 1 : 0);
    return 0;
}
#endif /* (ZVP_FEAT_FOCUS_BRACKET || ZVP_FEAT_FILM_BRACKET) && !ZVP_HOST_TEST */

#if ZVP_FEAT_FOCUS_BRACKET
#if !defined(ZVP_HOST_TEST)
static int fb_plat_read_lens_info(zvp_fb_lens_info_t *out_info)
{
    if (!out_info) {
        return -EINVAL;
    }
    memset(out_info, 0, sizeof(*out_info));

    out_info->in_playback = zvp_hal_is_playback_open();
    (void)safety_read_lens_focal(&out_info->focal_x10, &out_info->has_electronic_lens);

    int val = 0;
    if (zvp_hal_model_query_int(ZVP_SONY_MODEL_CAMERA_VIEW, ZVP_SONY_INFO_FOCUS_MODE,
                                ZVP_SONY_PKEY_FOCUS_MODE_CUR, &val)) {
        out_info->focus_mode = val;
        out_info->focus_mode_valid = true;
    }
    if (zvp_hal_model_query_int(ZVP_SONY_MODEL_CAMERA_VIEW, ZVP_SONY_INFO_FOCUS_DIST,
                                ZVP_SONY_PKEY_FOCUS_DIST, &val)) {
        out_info->focus_dist = val;
        out_info->focus_dist_valid = true;
    }
    if (zvp_hal_model_query_int(ZVP_SONY_MODEL_CAMERA_VIEW, ZVP_SONY_INFO_MF_BAR,
                                ZVP_SONY_PKEY_MF_BAR, &val)) {
        out_info->mf_bar_val = val;
        out_info->mf_bar_valid = true;
    }
    return 0;
}

static int fb_plat_set_focus_mode(int32_t mode)
{
    const unsigned long k = ZVP_SONY_PKEY_FOCUS_MODE_SET;
    const int v = (int)mode;
    int native_rc = 0;
    int rc = zvp_hal_model_exec_ints(true, ZVP_SONY_MODEL_CAMERA_VIEW, ZVP_SONY_EXEC_FOCUS_MODE,
                                     1u, &k, &v, &native_rc);
    zvp_logf("[fb] setFocusMode(11,14) mode=%d native_rc=%d rc=%d", v, native_rc, rc);
    return rc;
}

static int fb_plat_step_focus_start(zvp_fb_focus_method_t method,
                                    zvp_fb_dir_t dir,
                                    uint8_t step_size,
                                    bool *out_needs_stop_pulse,
                                    bool *out_limit_reached,
                                    uint32_t *out_diag_rc)
{
    if (out_needs_stop_pulse) *out_needs_stop_pulse = false;
    if (out_limit_reached) *out_limit_reached = false;
    if (out_diag_rc) *out_diag_rc = 0u;

    int dir_val = (dir == ZVP_FB_DIR_NEAR_TO_FAR) ? 1 : 0;

    if (method == ZVP_FB_METHOD_STEP_FOCUS) {
        zvp_logf("[fb] StepFocus(11,191) unsafe on ZV-E10, fallback to FocusDrive(11,25)");
    }

    int drive_speed = 3;
    uint8_t rep_cnt = 1u;
    zvp_fb_step_profile(step_size, &drive_speed, &rep_cnt);
    const unsigned long keys[2] = { ZVP_SONY_PKEY_WPH_DRV_VAL, ZVP_SONY_PKEY_WPH_DRV_DIR };
    const int vals[2] = { drive_speed, dir_val };
    int native_rc = 0;
    int rc = zvp_hal_model_exec_ints(true, ZVP_SONY_MODEL_CAMERA_VIEW,
                                     ZVP_SONY_EXEC_WPH_FOCUS_DRV,
                                     2u, keys, vals, &native_rc);
    if (out_diag_rc) {
        *out_diag_rc = (uint32_t)native_rc;
    }
    zvp_logf("[fb] FocusDrive(11,25) dir=%d spd=%d step=%u rep=%u native_rc=%d rc=%d",
             dir_val, drive_speed, (unsigned)step_size, (unsigned)rep_cnt, native_rc, rc);
    return rc;
}

static int fb_plat_trigger_shutter(zvp_fb_shutter_mode_t mode,
                                   bool s1_down,
                                   bool s2_down,
                                   bool is_release_edge)
{
    if (mode == ZVP_FB_SHUTTER_MODEL_EXEC) {
        return fb_remote_shutter_exec(s2_down, is_release_edge);
    }

    if (is_release_edge) {
        zvp_runtime_set_virtual_shutter(false, false);
        int rc2 = zvp_runtime_inject_input_event(0x15010031u); /* S2 release */
        int rc1 = zvp_runtime_inject_input_event(0x15010021u); /* S1 release */
        if (rc2 != 0 || rc1 != 0) {
            zvp_logf("[fb] inject REL failed rc2=%d rc1=%d", rc2, rc1);
        }
        return 0;
    }
    if (s2_down) {
        zvp_runtime_set_virtual_shutter(true, true);
        int rc = zvp_runtime_inject_input_event(0x15010032u); /* S2 press */
        if (rc != 0) {
            zvp_runtime_set_virtual_shutter(true, false);
            zvp_logf("[fb] inject S2 failed rc=%d", rc);
        }
        return rc;
    }
    if (s1_down) {
        zvp_runtime_set_virtual_shutter(true, false);
        int rc = zvp_runtime_inject_input_event(0x15010022u); /* S1 press */
        if (rc != 0) {
            zvp_runtime_set_virtual_shutter(false, false);
            zvp_logf("[fb] inject S1 failed rc=%d", rc);
        }
        return rc;
    }
    return 0;
}
#endif /* !ZVP_HOST_TEST */

int zvp_bridge_init_fb_ops(zvp_fb_platform_ops_t *out_ops)
{
    if (!out_ops) {
        return -1;
    }
    memset(out_ops, 0, sizeof(*out_ops));
#if !defined(ZVP_HOST_TEST)
    out_ops->read_lens_info      = fb_plat_read_lens_info;
    out_ops->set_focus_mode      = fb_plat_set_focus_mode;
    out_ops->step_focus_start    = fb_plat_step_focus_start;
    out_ops->step_focus_stop     = NULL;
    out_ops->trigger_shutter     = fb_plat_trigger_shutter;
    out_ops->get_write_still_seq = zvp_runtime_get_write_still_seq;
    out_ops->get_exposure_seq    = zvp_runtime_get_exposure_seq;
    out_ops->log_msg             = zvp_hal_log_msg;
#endif
    return 0;
}
#endif /* ZVP_FEAT_FOCUS_BRACKET */

#if ZVP_FEAT_FILM_BRACKET
#if !defined(ZVP_HOST_TEST)
static int fbrk_plat_apply_temp_slot(int sel)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) {
        return -1;
    }
    return zvp_lut_apply_temp_slot(&rt->lut, sel);
}

static int fbrk_plat_restore_active_slot(void)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) {
        return -1;
    }
    return zvp_lut_restore_active_slot(&rt->lut);
}

static int fbrk_plat_get_active_sel(void)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) {
        return 0;
    }
    return (int)rt->lut.active_sel;
}

static int fbrk_plat_trigger_shutter(bool s1_down, bool s2_down, bool is_release_edge)
{
    (void)s1_down; /* 胶片包围补拍仅需要 S2 遥控曝光 */
    return fb_remote_shutter_exec(s2_down, is_release_edge);
}

static uint32_t fbrk_plat_get_live_hits(void)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) {
        return 0u;
    }
    return zvp_lut_get_live_hits(&rt->lut);
}

static bool fbrk_plat_is_playback_open(void)
{
    return zvp_hal_is_playback_open();
}

static bool fbrk_plat_is_movie_recording(void)
{
    return zvp_hal_is_movie_recording();
}

static bool fbrk_plat_is_focus_bracket_running(void)
{
#if ZVP_FEAT_FOCUS_BRACKET
    zvp_runtime_t *rt = zvp_runtime_get();
    return rt ? zvp_fb_is_running(&rt->fb) : false;
#else
    return false;
#endif
}
#endif /* !ZVP_HOST_TEST */

int zvp_bridge_init_fbracket_ops(zvp_fbrk_platform_ops_t *out_ops)
{
    if (!out_ops) {
        return -1;
    }
    memset(out_ops, 0, sizeof(*out_ops));
#if !defined(ZVP_HOST_TEST)
    out_ops->apply_temp_slot           = fbrk_plat_apply_temp_slot;
    out_ops->restore_active_slot       = fbrk_plat_restore_active_slot;
    out_ops->get_active_sel            = fbrk_plat_get_active_sel;
    out_ops->trigger_shutter           = fbrk_plat_trigger_shutter;
    out_ops->get_write_still_seq       = zvp_runtime_get_write_still_seq;
    out_ops->get_exposure_seq          = zvp_runtime_get_exposure_seq;
    out_ops->get_live_hits             = fbrk_plat_get_live_hits;
    out_ops->is_playback_open          = fbrk_plat_is_playback_open;
    out_ops->is_movie_recording        = fbrk_plat_is_movie_recording;
    out_ops->is_focus_bracket_running  = fbrk_plat_is_focus_bracket_running;
    out_ops->log_msg                   = zvp_hal_log_msg;
#endif
    return 0;
}
#endif /* ZVP_FEAT_FILM_BRACKET */
