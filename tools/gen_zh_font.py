#!/usr/bin/env python3
"""
从 Windows 系统字体自动生成 ZV-E10 UI 专用精简 LVGL v9.2 4bpp 中文字体 C 文件。
自动递归扫描 src/**/*.c、src/**/*.h 与 include/*.h 中的所有字符，保证运行时零缺字方框。
"""
from __future__ import annotations

import argparse
import glob
import math
import os
import unicodedata
from PIL import Image, ImageChops, ImageDraw, ImageFont

FONT_CANDIDATES = [
    r"C:\Windows\Fonts\msyhbd.ttc",
    r"C:\Windows\Fonts\msyh.ttc",
    r"C:\Windows\Fonts\msyh.ttf",
    r"C:\Windows\Fonts\simhei.ttf",
    r"C:\Windows\Fonts\simsun.ttc",
]

EXTRA_FALLBACK_TEXT = (
    "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
    "°·—（）【】：，。！？/+-_% "
    "待机原厂已开启关闭解锁中等待网络服务加载自动信道频段设置与安全"
    "按键唤醒长按短按独占推荐屏幕翻转跟随保持正向菜单就绪确认复位"
    "再次点击恢复默认未检测到扩展状态运行模式仅保留屏蔽卡禁用文件提示"
    "请重启或验证版本错误成功失败卡控熔断激活插卡退出方向触控"
    "自定义快门音拍摄界面小悬浮窗音频选择立即试听播放内置苏哈传奇连拍王"
    "播转换检查目录按下自动启用未发现阿莱哈苏"
)


def pick_font_path() -> str:
    for p in FONT_CANDIDATES:
        if os.path.exists(p):
            return p
    raise FileNotFoundError("未找到 Windows 中文字体文件 (msyh / simhei / simsun)")


def collect_codepoints(root: str, en_only: bool = False) -> list[int]:
    cps = set(range(0x20, 0x7F))
    for cp in (0x00B0, 0x00B7, 0x00D7, 0x2014, 0x2192, 0x2265, 0x25BC):
        cps.add(cp)
    if en_only:
        return sorted(cps)

    for ch in EXTRA_FALLBACK_TEXT:
        if ord(ch) >= 0x20:
            cps.add(ord(ch))

    patterns = [
        os.path.join(root, "src", "**", "*.c"),
        os.path.join(root, "src", "**", "*.h"),
        os.path.join(root, "include", "**", "*.h"),
    ]
    for pat in patterns:
        for path in glob.glob(pat, recursive=True):
            base = os.path.basename(path)
            if base.startswith("zvp_font_"):
                continue
            with open(path, "r", encoding="utf-8", errors="ignore") as f:
                text = f.read()
            for ch in text:
                cp = ord(ch)
                if cp > 0x7E and not (0xE000 <= cp <= 0xF8FF) and ch not in ("\r", "\n", "\t"):
                    cps.add(cp)

    return sorted(cps)


def render_font_c(font_path: str, px_size: int, sym_name: str, out_path: str, cps: list[int], notice: str | None = None) -> None:
    font = ImageFont.truetype(font_path, px_size)
    ascent, descent = font.getmetrics()
    line_height = ascent + descent
    base_line = descent

    ascii_cps = [cp for cp in cps if 0x20 <= cp <= 0x7E]
    extra_cps = [cp for cp in cps if cp > 0x7E]
    ordered_cps = ascii_cps + extra_cps

    bitmap_bytes: list[int] = []
    glyph_entries: list[tuple[int, int, int, int, int, int, int]] = []

    for cp in ordered_cps:
        ch = chr(cp)
        adv = font.getlength(ch)
        adv_w = max(1, int(round(adv * 16)))

        if cp == 0x20:
            glyph_entries.append((cp, len(bitmap_bytes), adv_w, 0, 0, 0, 0))
            continue

        bbox = font.getbbox(ch, anchor="ls")
        if not bbox:
            glyph_entries.append((cp, len(bitmap_bytes), adv_w, 0, 0, 0, 0))
            continue

        x0, y0, x1, y1 = bbox
        w = max(0, x1 - x0)
        h = max(0, y1 - y0)
        if w == 0 or h == 0:
            glyph_entries.append((cp, len(bitmap_bytes), adv_w, 0, 0, 0, 0))
            continue

        img = Image.new("L", (w, h), 0)
        draw = ImageDraw.Draw(img)
        draw.text((-x0, -y0), ch, fill=255, font=font, anchor="ls")
        px = img.tobytes()

        nibbles = [min(15, (b + 8) // 17) for b in px]
        if len(nibbles) & 1:
            nibbles.append(0)
        packed = [(nibbles[i] << 4) | nibbles[i + 1] for i in range(0, len(nibbles), 2)]

        ofs_x = x0
        ofs_y = -y1
        b_idx = len(bitmap_bytes)
        bitmap_bytes.extend(packed)
        glyph_entries.append((cp, b_idx, adv_w, w, h, ofs_x, ofs_y))

    with open(out_path, "w", encoding="utf-8", newline="\n") as f:
        if notice:
            f.write(notice + "\n")
        else:
            f.write("/* 自动生成的 ZV-E10 UI 精简 4bpp 中文字体 (由 tools/gen_zh_font.py 生成) */\n")
        f.write('#include "lvgl.h"\n\n')

        f.write("static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {\n")
        for i in range(0, len(bitmap_bytes), 16):
            chunk = ", ".join(f"0x{b:02x}" for b in bitmap_bytes[i:i + 16])
            f.write(f"    {chunk},\n")
        f.write("};\n\n")

        f.write("static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {\n")
        f.write("    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},\n")
        for cp, b_idx, adv_w, w, h, ox, oy in glyph_entries:
            f.write(
                f"    {{.bitmap_index = {b_idx}, .adv_w = {adv_w}, .box_w = {w}, .box_h = {h}, .ofs_x = {ox}, .ofs_y = {oy}}}, /* U+{cp:04X} */\n"
            )
        f.write("};\n\n")

        ascii_start = ascii_cps[0]
        ascii_span = ascii_cps[-1] - ascii_start + 1
        sparse_ascii = ascii_span != len(ascii_cps)
        if sparse_ascii:
            ascii_offsets = ", ".join(f"0x{cp - ascii_start:04x}" for cp in ascii_cps)
            f.write(f"static const uint16_t unicode_list_ascii[] = {{{ascii_offsets}}};\n\n")

        base_extra = extra_cps[0] if extra_cps else 0x80
        if extra_cps:
            f.write("static const uint16_t unicode_list_extra[] = {\n")
            for i in range(0, len(extra_cps), 12):
                chunk = ", ".join(f"0x{cp - base_extra:04x}" for cp in extra_cps[i:i + 12])
                f.write(f"    {chunk},\n")
            f.write("};\n\n")

        range_len_extra = (extra_cps[-1] - base_extra + 1) if extra_cps else 1
        glyph_id_extra_start = 1 + len(ascii_cps)

        f.write("static const lv_font_fmt_txt_cmap_t cmaps[] = {\n")
        f.write("    {\n")
        f.write(f"        .range_start = {ascii_start}, .range_length = {ascii_span}, .glyph_id_start = 1,\n")
        if sparse_ascii:
            f.write("        .unicode_list = unicode_list_ascii, .glyph_id_ofs_list = NULL,\n")
            f.write(f"        .list_length = {len(ascii_cps)}, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY\n")
        else:
            f.write("        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0,\n")
            f.write("        .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY\n")
        f.write("    },\n")
        if extra_cps:
            f.write("    {\n")
            f.write(f"        .range_start = {base_extra}, .range_length = {range_len_extra}, .glyph_id_start = {glyph_id_extra_start},\n")
            f.write("        .unicode_list = unicode_list_extra, .glyph_id_ofs_list = NULL,\n")
            f.write(f"        .list_length = {len(extra_cps)}, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY\n")
            f.write("    },\n")
        f.write("};\n\n")

        f.write("static const lv_font_fmt_txt_dsc_t font_dsc = {\n")
        f.write("    .glyph_bitmap = glyph_bitmap,\n")
        f.write("    .glyph_dsc = glyph_dsc,\n")
        f.write("    .cmaps = cmaps,\n")
        f.write("    .kern_dsc = NULL,\n")
        f.write("    .kern_scale = 0,\n")
        f.write(f"    .cmap_num = {2 if extra_cps else 1},\n")
        f.write("    .bpp = 4,\n")
        f.write("    .kern_classes = 0,\n")
        f.write("    .bitmap_format = 0,\n")
        f.write("};\n\n")

        f.write(f"const lv_font_t {sym_name} = {{\n")
        f.write("    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,\n")
        f.write("    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,\n")
        f.write(f"    .line_height = {line_height},\n")
        f.write(f"    .base_line = {base_line},\n")
        f.write("    .subpx = LV_FONT_SUBPX_NONE,\n")
        f.write("    .underline_position = -1,\n")
        f.write("    .underline_thickness = 1,\n")
        f.write("    .dsc = &font_dsc,\n")
        f.write("    .fallback = &lv_font_montserrat_14,\n")
        f.write("};\n")

    print(f"生成 {out_path}: {len(ordered_cps)} 字形 (含 {len(extra_cps)} 非ASCII), 位图 {len(bitmap_bytes)} 字节")


def _star_polygon(cx: float, cy: float, r_outer: float, r_inner: float) -> list[tuple[float, float]]:
    pts: list[tuple[float, float]] = []
    for k in range(10):
        ang = -math.pi / 2.0 + k * math.pi / 5.0
        r = r_outer if (k % 2 == 0) else r_inner
        pts.append((cx + r * math.cos(ang), cy + r * math.sin(ang)))
    return pts


def draw_lut_icon_20(idx: int) -> Image.Image:
    """绘制 20x20 4bpp 灰度语义摄影图标 (80x80 4x 超采样后 LANCZOS 下采样)."""
    img = Image.new("L", (80, 80), 0)
    d = ImageDraw.Draw(img)
    if idx == 0:
        # 强度：双圆重叠混合（左实心满白 + 右半透中灰 53%）
        layer_r = Image.new("L", (80, 80), 0)
        ImageDraw.Draw(layer_r).ellipse((30, 20, 70, 60), fill=136)
        layer_l = Image.new("L", (80, 80), 0)
        ImageDraw.Draw(layer_l).ellipse((10, 20, 50, 60), fill=255)
        img = ImageChops.lighter(layer_r, layer_l)
    elif idx == 1:
        # 对比：经典左实心白 + 右空心圆
        d.pieslice((12, 12, 68, 68), start=90, end=270, fill=255)
        d.ellipse((12, 12, 68, 68), outline=255, width=6)
    elif idx == 2:
        # 高光：圆环上半实心亮白 + 顶部柔和辉光短线
        d.ellipse((19, 24, 61, 66), outline=136, width=6)
        d.pieslice((19, 24, 61, 66), start=180, end=360, fill=255)
        d.line([(40, 7), (40, 16)], fill=255, width=6)
        d.line([(20, 14), (25, 21)], fill=187, width=5)
        d.line([(60, 14), (55, 21)], fill=187, width=5)
    elif idx == 3:
        # 阴影：圆环下半暗灰填充 + 底部月牙加粗轮廓
        d.ellipse((19, 16, 61, 58), outline=204, width=6)
        d.pieslice((19, 16, 61, 58), start=0, end=180, fill=119)
        d.arc((12, 16, 68, 68), start=15, end=165, fill=255, width=7)
    elif idx == 4:
        # 褪色：三道由白到淡灰的竖阶渐隐色块 (100% / 53% / 27%)
        d.rectangle((12, 16, 27, 64), fill=255)
        d.rectangle((32, 16, 47, 64), fill=136)
        d.rectangle((52, 16, 67, 64), fill=68)
    elif idx == 5:
        # 饱和：经典实心水滴 + 左侧反光月牙
        # 下半圆形 (cx=40, cy=50, r=23) + 上方光滑三角衔接至顶点 (40, 10)
        d.polygon([(40, 10), (19, 41), (61, 41)], fill=255)
        d.ellipse((17, 27, 63, 73), fill=255)
        # 左侧内部擦出镂空反光月牙
        d.arc((24, 30, 48, 62), start=125, end=230, fill=0, width=6)
    elif idx == 6:
        # 锐度：左半实心白 + 右半空心的锐利等腰三角形
        d.polygon([(40, 12), (40, 66), (12, 66)], fill=255)
        d.line([(40, 12), (68, 66), (12, 66), (40, 12)], fill=255, width=6)
    elif idx == 7:
        # 重置：逆时针环形复位箭头
        d.arc((12, 12, 68, 68), start=210, end=135, fill=255, width=7)
        d.polygon([(9, 36), (15, 14), (33, 28)], fill=255)
    elif idx == 8:
        # 颗粒：6 颗非对称错落的大/中/小胶片银盐微粒
        for cx, cy, r, val in (
            (21.0, 22.0, 8.0, 255),
            (54.0, 17.5, 5.0, 153),
            (41.0, 39.0, 9.5, 221),
            (64.0, 45.0, 6.2, 136),
            (19.0, 57.5, 5.5, 153),
            (45.0, 64.0, 7.5, 255),
        ):
            d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=val)
    elif idx == 9:
        # 黑柔：中心实心亮核 + 外圈柔和弥散光晕环 (4bpp 多级灰度 Bloom)
        l_outer = Image.new("L", (80, 80), 0)
        ImageDraw.Draw(l_outer).ellipse((9, 9, 71, 71), fill=51)
        l_mid = Image.new("L", (80, 80), 0)
        ImageDraw.Draw(l_mid).ellipse((18, 18, 62, 62), fill=102)
        l_core = Image.new("L", (80, 80), 0)
        ImageDraw.Draw(l_core).ellipse((28, 28, 52, 52), fill=255)
        img = ImageChops.lighter(l_outer, ImageChops.lighter(l_mid, l_core))
    elif idx == 10:
        # 收藏：U+E00A 实心正五角星 (20x20)
        d.polygon(_star_polygon(40.0, 42.0, 31.0, 13.0), fill=255)
    elif idx == 11:
        # WB-AB：U+E00B
        d.rounded_rectangle((30, 10, 50, 52), radius=10, outline=255, width=6)
        d.ellipse((22, 42, 58, 72), outline=255, width=6)
        d.ellipse((30, 50, 50, 65), fill=255)
        d.line([(40, 25), (40, 52)], fill=255, width=6)
        d.line([(55, 20), (67, 20)], fill=255, width=5)
        d.line([(55, 32), (65, 32)], fill=255, width=5)
    elif idx == 12:
        # WB-GM：U+E00C
        d.ellipse((15, 15, 65, 65), outline=255, width=6)
        d.line([(40, 10), (40, 70)], fill=255, width=5)
        d.line([(10, 40), (70, 40)], fill=255, width=5)
        d.ellipse((30, 30, 50, 50), fill=255)
    elif idx == 13:
        # 阴影分离色调：U+E00D
        d.rounded_rectangle((12, 12, 68, 68), radius=7, outline=255, width=6)
        d.polygon([(15, 17), (15, 65), (63, 65)], fill=255)
    elif idx == 14:
        # 高光分离色调：U+E00E
        d.rounded_rectangle((12, 12, 68, 68), radius=7, outline=255, width=6)
        d.polygon([(17, 15), (65, 15), (65, 63)], fill=255)
    return img.resize((20, 20), Image.Resampling.LANCZOS)


def draw_lut_top_icon_20(idx: int) -> Image.Image:
    img = Image.new("L", (80, 80), 0)
    d = ImageDraw.Draw(img)
    if idx == 0:
        # U+E008 关闭：经典圆形斜杠禁用符号
        d.ellipse((12, 12, 68, 68), outline=255, width=8)
        d.line([(21, 59), (59, 21)], fill=255, width=8)
    elif idx == 1:
        # U+E009 SD卡导入：斜切角SD卡轮廓 + 金手指 + 向下导入箭头
        d.line([(16, 10), (49, 10), (64, 25), (64, 70), (16, 70), (16, 10)],
               fill=255, width=7, joint="curve")
        for kx in (27, 36, 45):
            d.line([(kx, 17), (kx, 26)], fill=255, width=4)
        d.rectangle((36, 33, 44, 49), fill=255)
        d.polygon([(26, 46), (54, 46), (40, 62)], fill=255)
    elif idx == 2:
        # U+E00A 收藏夹：实心正五角星 (20x20)
        d.polygon(_star_polygon(40.0, 42.0, 29.0, 12.2), fill=255)
    return img.resize((20, 20), Image.Resampling.LANCZOS)


def append_lut_icons_c(out_path: str) -> None:
    bitmap_bytes: list[int] = []
    glyph_entries: list[tuple[int, int]] = []
    for idx in range(15):
        img = draw_lut_icon_20(idx)
        px = img.tobytes()
        nibbles = [min(15, (b + 8) // 17) for b in px]
        if len(nibbles) & 1:
            nibbles.append(0)
        packed = [(nibbles[i] << 4) | nibbles[i + 1] for i in range(0, len(nibbles), 2)]
        glyph_entries.append((0xE000 + idx, len(bitmap_bytes)))
        bitmap_bytes.extend(packed)

    top_bitmap: list[int] = []
    top_entries: list[tuple[int, int]] = []
    for idx in range(3):
        img = draw_lut_top_icon_20(idx)
        px = img.tobytes()
        nibbles = [min(15, (b + 8) // 17) for b in px]
        if len(nibbles) & 1:
            nibbles.append(0)
        packed = [(nibbles[i] << 4) | nibbles[i + 1] for i in range(0, len(nibbles), 2)]
        top_entries.append((0xE008 + idx, len(top_bitmap)))
        top_bitmap.extend(packed)

    with open(out_path, "a", encoding="utf-8", newline="\n") as f:
        f.write("\n/* 内嵌 15 个 20x20 4bpp 灰度抗锯齿 LUT 摄影微调图标 (U+E000..U+E00E) */\n")
        f.write("static LV_ATTRIBUTE_LARGE_CONST const uint8_t lut_icon_bitmap[] = {\n")
        for i in range(0, len(bitmap_bytes), 16):
            chunk = ", ".join(f"0x{b:02x}" for b in bitmap_bytes[i:i + 16])
            f.write(f"    {chunk},\n")
        f.write("};\n\n")
        f.write("static const lv_font_fmt_txt_glyph_dsc_t lut_icon_glyph_dsc[] = {\n")
        f.write("    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},\n")
        for cp, b_idx in glyph_entries:
            f.write(
                f"    {{.bitmap_index = {b_idx}, .adv_w = 320, .box_w = 20, .box_h = 20, .ofs_x = 0, .ofs_y = 0}}, /* U+{cp:04X} */\n"
            )
        f.write("};\n\n")
        f.write("static const lv_font_fmt_txt_cmap_t lut_icon_cmaps[] = {\n")
        f.write("    {\n")
        f.write("        .range_start = 0xE000, .range_length = 15, .glyph_id_start = 1,\n")
        f.write("        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0,\n")
        f.write("        .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY\n")
        f.write("    },\n")
        f.write("};\n\n")
        f.write("static const lv_font_fmt_txt_dsc_t lut_icon_font_dsc = {\n")
        f.write("    .glyph_bitmap = lut_icon_bitmap,\n")
        f.write("    .glyph_dsc = lut_icon_glyph_dsc,\n")
        f.write("    .cmaps = lut_icon_cmaps,\n")
        f.write("    .kern_dsc = NULL,\n")
        f.write("    .kern_scale = 0,\n")
        f.write("    .cmap_num = 1,\n")
        f.write("    .bpp = 4,\n")
        f.write("    .kern_classes = 0,\n")
        f.write("    .bitmap_format = 0,\n")
        f.write("};\n\n")
        f.write("const lv_font_t zvp_font_lut_icons = {\n")
        f.write("    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,\n")
        f.write("    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,\n")
        f.write("    .line_height = 20,\n")
        f.write("    .base_line = 0,\n")
        f.write("    .subpx = LV_FONT_SUBPX_NONE,\n")
        f.write("    .underline_position = -1,\n")
        f.write("    .underline_thickness = 1,\n")
        f.write("    .dsc = &lut_icon_font_dsc,\n")
        f.write("    .fallback = NULL,\n")
        f.write("};\n")

        f.write("\n/* 内嵌 3 个 20x20 4bpp 抗锯齿 LUT 顶栏图标 (U+E008=关闭, U+E009=SD卡导入, U+E00A=收藏夹) */\n")
        f.write("static LV_ATTRIBUTE_LARGE_CONST const uint8_t lut_top_icon_bitmap[] = {\n")
        for i in range(0, len(top_bitmap), 16):
            chunk = ", ".join(f"0x{b:02x}" for b in top_bitmap[i:i + 16])
            f.write(f"    {chunk},\n")
        f.write("};\n\n")
        f.write("static const lv_font_fmt_txt_glyph_dsc_t lut_top_icon_glyph_dsc[] = {\n")
        f.write("    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},\n")
        for cp, b_idx in top_entries:
            f.write(
                f"    {{.bitmap_index = {b_idx}, .adv_w = 320, .box_w = 20, .box_h = 20, .ofs_x = 0, .ofs_y = 0}}, /* U+{cp:04X} */\n"
            )
        f.write("};\n\n")
        f.write("static const lv_font_fmt_txt_cmap_t lut_top_icon_cmaps[] = {\n")
        f.write("    {\n")
        f.write("        .range_start = 0xE008, .range_length = 3, .glyph_id_start = 1,\n")
        f.write("        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0,\n")
        f.write("        .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY\n")
        f.write("    },\n")
        f.write("};\n\n")
        f.write("static const lv_font_fmt_txt_dsc_t lut_top_icon_font_dsc = {\n")
        f.write("    .glyph_bitmap = lut_top_icon_bitmap,\n")
        f.write("    .glyph_dsc = lut_top_icon_glyph_dsc,\n")
        f.write("    .cmaps = lut_top_icon_cmaps,\n")
        f.write("    .kern_dsc = NULL,\n")
        f.write("    .kern_scale = 0,\n")
        f.write("    .cmap_num = 1,\n")
        f.write("    .bpp = 4,\n")
        f.write("    .kern_classes = 0,\n")
        f.write("    .bitmap_format = 0,\n")
        f.write("};\n\n")
        f.write("const lv_font_t zvp_font_lut_top_icons = {\n")
        f.write("    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,\n")
        f.write("    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,\n")
        f.write("    .line_height = 20,\n")
        f.write("    .base_line = 0,\n")
        f.write("    .subpx = LV_FONT_SUBPX_NONE,\n")
        f.write("    .underline_position = -1,\n")
        f.write("    .underline_thickness = 1,\n")
        f.write("    .dsc = &lut_top_icon_font_dsc,\n")
        f.write("    .fallback = NULL,\n")
        f.write("};\n")


def generate_vietnamese(root: str, font_path: str) -> None:
    # NFC Vietnamese vowels with all six tones, including uppercase for filenames.
    chars = set("đĐ°·×—≥▼")
    for vowel in "aăâeêioôơuưyAĂÂEÊIOÔƠUƯY":
        for tone in ("", "\u0300", "\u0301", "\u0309", "\u0303", "\u0323"):
            chars.add(unicodedata.normalize("NFC", vowel + tone))
    cps = sorted(set(range(0x20, 0x7f)) | {ord(ch) for ch in chars})
    notice = ("/* Generated by tools/gen_zh_font.py from Barlow Semi Condensed.\n"
              " * Copyright 2017 The Barlow Project Authors.\n"
              " * SIL Open Font License 1.1: assets/fonts/BarlowSemiCondensed-OFL.txt */")
    for size in (18, 20, 24):
        path = os.path.join(root, "src", f"zvp_font_vi{size}.c")
        render_font_c(font_path, size, f"zvp_font_zh{size}", path, cps, notice)
        if size == 18:
            append_lut_icons_c(path)


def refresh_icons_in_file(out_path: str) -> None:
    with open(out_path, "r", encoding="utf-8") as f:
        content = f.read()
    marker = "\n/* 内嵌"
    pos = content.find(marker)
    if pos < 0:
        raise RuntimeError(f"未在 {out_path} 中找到内嵌图标段标记")
    with open(out_path, "w", encoding="utf-8", newline="\n") as f:
        f.write(content[:pos] + "\n")
    append_lut_icons_c(out_path)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--vi-font", metavar="TTF",
        help="Generate only the Vietnamese fonts from Barlow Semi Condensed Regular",
    )
    parser.add_argument(
        "--refresh-icons-in", metavar="C_FILE",
        help="Only refresh embedded LUT icons at the bottom of an existing font C file",
    )
    args = parser.parse_args()
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    if args.refresh_icons_in:
        refresh_icons_in_file(args.refresh_icons_in)
        return
    if args.vi_font:
        generate_vietnamese(root, args.vi_font)
        return
    fp = pick_font_path()
    cps = collect_codepoints(root, en_only=False)
    render_font_c(fp, 24, "zvp_font_zh24", os.path.join(root, "src", "zvp_font_zh24.c"), cps)
    render_font_c(fp, 20, "zvp_font_zh20", os.path.join(root, "src", "zvp_font_zh20.c"), cps)
    zh18_path = os.path.join(root, "src", "zvp_font_zh18.c")
    render_font_c(fp, 18, "zvp_font_zh18", zh18_path, cps)
    append_lut_icons_c(zh18_path)

    en_cps = collect_codepoints(root, en_only=True)
    render_font_c(fp, 24, "zvp_font_zh24", os.path.join(root, "src", "zvp_font_en24.c"), en_cps)
    render_font_c(fp, 20, "zvp_font_zh20", os.path.join(root, "src", "zvp_font_en20.c"), en_cps)
    en18_path = os.path.join(root, "src", "zvp_font_en18.c")
    render_font_c(fp, 18, "zvp_font_zh18", en18_path, en_cps)
    append_lut_icons_c(en18_path)


if __name__ == "__main__":
    main()
