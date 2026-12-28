#!/usr/bin/env python3
"""Generate Include/SharkyBootMenuSugar.h for the "Aurora Night / Sugar" theme.

All assets are pre-rendered offline with Pillow and stored as C arrays:
  * Chinese / display typography: 8-bit alpha masks, PackBits RLE per row,
    wrapped in SHARKY_GLYPH_RUN (same struct used by the built-in Inter atlas).
  * The mascot illustration: 256-colour RGBA palette + per-row PackBits RLE.
  * Avatars / icons / ornaments: straight RGBA8.
Design space is 3048x2032; the C renderer scales every coordinate by
ScaleNum / 2032.

Usage:  python scripts/gen_sugar_assets.py [--work DIR]
"""
import argparse
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(REPO, "Include", "SharkyBootMenuSugar.h")
DESIGN_W, DESIGN_H = 3048, 2032

CN_FONT = r"C:\Windows\Fonts\NotoSansSC-VF.ttf"
SEGOE_BOLD = r"C:\Windows\Fonts\segoeuib.ttf"
HYPER_FONT = r"D:\DeepSeek工作区\_tmp_mi\whalegirl\MiSans-Bold.ttf"


# --------------------------------------------------------------------------
# helpers
# --------------------------------------------------------------------------
def packbits(data):
    """PackBits encoder matching SharkyDecodeRleStream()."""
    out = bytearray()
    n = len(data)
    i = 0
    while i < n:
        j = i + 1
        while j < n and data[j] == data[i] and j - i < 128:
            j += 1
        if j - i >= 3:
            out.append(0x80 | (j - i - 1))
            out.append(int(data[i]))
            i = j
        else:
            k = i
            while k < n and k - i < 128:
                if k + 2 < n and data[k] == data[k + 1] == data[k + 2]:
                    break
                k += 1
            if k == i:
                k = i + 1
            out.append(k - i - 1)
            out.extend(int(v) for v in data[i:k])
            i = k
    return bytes(out)


def cn_font(size, weight=400):
    f = ImageFont.truetype(CN_FONT, size)
    try:
        f.set_variation_by_axes([weight])
    except Exception as exc:  # pragma: no cover
        print("warn: variation:", exc)
    return f


def encode_alpha_mask(alpha_u8):
    """alpha_u8: HxW uint8 array -> (row_offsets list, rle bytes)."""
    h, w = alpha_u8.shape
    offs = [0]
    blob = bytearray()
    for y in range(h):
        row = packbits(bytes(alpha_u8[y].tobytes()))
        blob += row
        offs.append(len(blob))
    return offs, bytes(blob)


class Mask:
    def __init__(self, name, x, y, sw, sh, offs, data):
        self.name = name
        self.x, self.y, self.w, self.h = x, y, sw, sh
        self.offs, self.data = offs, data


MASKS = []


def make_text_mask(name, text, font, xy, anchor="mm"):
    """Render text on a transparent full-size canvas, tight-crop ink, RLE."""
    img = Image.new("L", (DESIGN_W, DESIGN_H), 0)
    d = ImageDraw.Draw(img)
    d.text(xy, text, font=font, fill=255, anchor=anchor)
    arr = np.asarray(img)
    ys, xs = np.nonzero(arr)
    assert len(xs) > 0, name
    x0, x1 = int(xs.min()), int(xs.max()) + 1
    y0, y1 = int(ys.min()), int(ys.max()) + 1
    crop = arr[y0:y1, x0:x1]
    offs, data = encode_alpha_mask(crop)
    m = Mask(name, x0, y0, x1 - x0, y1 - y0, offs, data)
    MASKS.append(m)
    print("mask %-18s x=%4d y=%4d w=%4d h=%3d rle=%6d raw=%d" % (
        name, m.x, m.y, m.w, m.h, len(data), m.w * m.h))
    assert m.w <= 1088, (name, m.w)
    return m


def rgba_icon_from_pillow(name, im):
    """im: RGBA image -> downscaled to target, stored straight."""
    return im


def emit_bytes(lines, name, data, per=24):
    lines.append("static const sharky_u8 %s[%d] = {" % (name, len(data)))
    for i in range(0, len(data), per):
        chunk = data[i:i + per]
        lines.append("  " + ",".join("0x%02x" % v for v in chunk) + ",")
    lines.append("};")


def emit_u32(lines, name, data, per=12, suffix="u"):
    lines.append("static const sharky_u32 %s[%d] = {" % (name, len(data)))
    fmt = "0x%%08X%s" % suffix
    for i in range(0, len(data), per):
        lines.append("  " + ",".join(fmt % (v & 0xFFFFFFFF) for v in data[i:i + per]) + ",")
    lines.append("};")


# --------------------------------------------------------------------------
# icon painters (RGBA, 4x supersampled then LANCZOS -> 118x118)
# --------------------------------------------------------------------------
def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def hexcol(c):
    return (c >> 16 & 255, c >> 8 & 255, c & 255)


def make_win_icon():
    S = 4
    n = 118 * S
    im = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((0, 0, n - 1, n - 1), radius=28 * S, fill=hexcol(0x282E4E))
    g = 8 * S
    q = (int(n * 0.56) - g) // 2
    x = int(n * 0.22)
    y = int(n * 0.22)
    c1, c2 = (86, 178, 255), (52, 132, 247)
    for i, (px, py) in enumerate([(0, 0), (q + g, 0), (0, q + g), (q + g, q + g)]):
        d.rounded_rectangle((x + px, y + py, x + px + q, y + py + q), radius=6 * S,
                            fill=lerp(c1, c2, i / 3))
    return im.resize((118, 118), Image.LANCZOS)


def make_h_icon():
    """HyperOS wordmark tile: blue rounded square + white MiSans Bold "HyperOS"."""
    S = 4
    n = 118 * S
    r = 28 * S
    grad = Image.new("RGB", (n, n), (0, 0, 0))
    gd = ImageDraw.Draw(grad)
    c1, c2 = (92, 150, 255), (60, 104, 242)
    for y in range(n):
        gd.line([(0, y), (n, y)], fill=lerp(c1, c2, y / (n - 1)))
    msk = Image.new("L", (n, n), 0)
    ImageDraw.Draw(msk).rounded_rectangle((0, 0, n - 1, n - 1), radius=r, fill=255)
    im = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    im.paste(grad, (0, 0), msk)
    txt = "HyperOS"
    target = int(n * 0.80)
    fs = int(n * 0.18)
    f = ImageFont.truetype(HYPER_FONT, fs)
    bb = f.getbbox(txt)
    while bb[2] - bb[0] < target:
        fs += 1
        f = ImageFont.truetype(HYPER_FONT, fs)
        bb = f.getbbox(txt)
    while bb[2] - bb[0] > target:
        fs -= 1
        f = ImageFont.truetype(HYPER_FONT, fs)
        bb = f.getbbox(txt)
    inkw, inkh = bb[2] - bb[0], bb[3] - bb[1]
    d = ImageDraw.Draw(im)
    d.text(((n - inkw) / 2 - bb[0], (n - inkh) / 2 - bb[1]), txt, font=f,
           fill=(255, 255, 255, 255))
    print("hyperos icon font size", fs, "ink", inkw, inkh)
    return im.resize((118, 118), Image.LANCZOS)


def make_bolt_icon():
    S = 4
    n = 118 * S
    im = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((0, 0, n - 1, n - 1), radius=28 * S, fill=(150, 128, 70, 255))
    pts = [(0.58, 0.12), (0.28, 0.54), (0.48, 0.54), (0.40, 0.88), (0.74, 0.42), (0.52, 0.42)]
    d.polygon([(px * n, py * n) for px, py in pts], fill=(255, 233, 150, 255))
    return im.resize((118, 118), Image.LANCZOS)


def make_check():
    """White circle + dark tick, 60x60 with AA (supersampled)."""
    S = 4
    n = 60 * S
    im = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.ellipse((0, 0, n - 1, n - 1), fill=(240, 238, 255, 235))
    d.line([(n * 0.28, n * 0.50), (n * 0.44, n * 0.66), (n * 0.72, n * 0.36)],
           fill=(72, 62, 133, 255), width=int(n * 0.105), joint="curve")
    # round the line ends
    for cx, cy in [(0.28, 0.50), (0.44, 0.66), (0.72, 0.36)]:
        r = n * 0.052
        d.ellipse((cx * n - r, cy * n - r, cx * n + r, cy * n + r), fill=(72, 62, 133, 255))
    return im.resize((60, 60), Image.LANCZOS)


def make_diamond(radius, alpha):
    S = 4
    n = radius * 2 + 4
    im = Image.new("RGBA", (n * S, n * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    c = n * S / 2.0
    r = radius * S
    d.polygon([(c, c - r), (c + r * 0.45, c), (c, c + r), (c - r * 0.45, c)],
              fill=(230, 225, 255, alpha))
    return im.resize((n, n), Image.LANCZOS)


def make_avatar(src, size=132):
    im = Image.open(src).convert("RGBA").resize((size * 4, size * 4), Image.LANCZOS)
    mask = Image.new("L", (size * 4, size * 4), 0)
    ImageDraw.Draw(mask).ellipse((0, 0, size * 4 - 1, size * 4 - 1), fill=255)
    out = Image.new("RGBA", (size * 4, size * 4), (0, 0, 0, 0))
    out.paste(im, (0, 0), mask)
    return out.resize((size, size), Image.LANCZOS)


# --------------------------------------------------------------------------
# main
# --------------------------------------------------------------------------
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--work", default=r"D:\DeepSeek工作区\_tmp_mi\whalegirl")
    ap.add_argument("--out", default=OUT)
    args = ap.parse_args()
    work = args.work

    # ---------------- typography ----------------
    f_title = cn_font(122, 700)
    f_sub = cn_font(38, 400)
    f_cardsub = cn_font(35, 400)
    f_pill = cn_font(32, 400)
    f_def = cn_font(26, 700)
    f_name = ImageFont.truetype(SEGOE_BOLD, 58)

    CX = 1040
    title = make_text_mask("Title", "选择启动系统", f_title, (CX, 258), "mm")
    sub = make_text_mask("Subtitle", "小米平板 6S Pro  ·  12 GB 内存  ·  512 GB 存储  ·  SM8550",
                         f_sub, (CX, 356), "mm")
    card_subs = []
    for i, s in enumerate(["ARM64 桌面系统  ·  229 GB NTFS", "小米澎湃OS 4  ·  Android 17",
                           "引导模式  ·  Fastboot"]):
        card_subs.append(make_text_mask("CardSub%d" % i, s, f_cardsub, (732, 560 + i * 232 + 139), "lm"))
    pill = make_text_mask("PillText", "请选择要进入的系统", f_pill, (CX, 1308), "mm")
    # hint pill positions (same arithmetic as the design mock)
    hints = ["↑ ↓  切换系统", "Enter  确认启动", "1-3  快速选择"]
    hint_w = [int(ImageDraw.Draw(Image.new("L", (1, 1))).textlength(t, font=f_pill)) + 88 for t in hints]
    total = sum(hint_w) + 2 * 24
    hx = CX - total // 2
    hint_masks, hint_boxes = [], []
    for i, (t, w) in enumerate(zip(hints, hint_w)):
        hint_masks.append(make_text_mask("Hint%d" % i, t, f_pill, (hx + w // 2, 1378 + 32), "mm"))
        hint_boxes.append((hx, w))
        hx += w + 24
    name_mask = make_text_mask("SugarName", "Sugar", f_name, (248, 142), "lm")
    def_mask = make_text_mask("DefaultChip", "默认", f_def, (0, 0), "lt")
    footer = make_text_mask("Footer", "Sugar's Boot Menu  ·  Aurora Night", cn_font(28, 400), (CX, 1960), "mm")
    # the default chip mask is positioned relatively: reset coords to 0,0 relative
    def_mask.x, def_mask.y = 0, 0

    # ---------------- images ----------------
    icons = [make_win_icon(), make_h_icon(), make_bolt_icon()]
    check = make_check()
    av = make_avatar(os.path.join(work, "avatar_src.png"))
    d20 = make_diamond(20, 255)
    d10 = make_diamond(10, 160)
    imgs = {
        "IconWin": icons[0], "IconHyper": icons[1], "IconFast": icons[2],
        "Check": check, "Avatar": av, "DiamondBig": d20, "DiamondSmall": d10,
    }

    # ---------------- mascot ----------------
    art_src = Image.open(os.path.join(work, "jadpp-whale-cheerful_full.webp")).convert("RGBA")
    AW, AH = 1130, 2032
    art = art_src.resize((AW, AH), Image.LANCZOS)
    q = art.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.FLOYDSTEINBERG)
    pal_rgba = q.getpalette("RGBA")
    assert pal_rgba is not None and len(pal_rgba) >= 1024
    palette = []
    for i in range(256):
        r, g, b, a = pal_rgba[i * 4:i * 4 + 4]
        palette.append((a << 24) | (r << 16) | (g << 8) | b)
    idx = np.asarray(q, dtype=np.uint8)
    assert idx.shape == (AH, AW)
    # verify reconstruction equals Pillow's RGBA conversion
    rec = np.asarray(q.convert("RGBA"))
    r = np.zeros((AH, AW, 4), np.uint8)
    arrp = np.array(palette, dtype=np.uint32)
    a = (arrp[idx] >> 24).astype(np.uint8)
    r[..., 0] = (arrp[idx] >> 16) & 255
    r[..., 1] = (arrp[idx] >> 8) & 255
    r[..., 2] = arrp[idx] & 255
    r[..., 3] = a
    assert np.array_equal(r, rec)
    offs = [0]
    blob = bytearray()
    for y in range(AH):
        blob += packbits(bytes(idx[y].tobytes()))
        offs.append(len(blob))
    art_rle = bytes(blob)
    print("art: %dx%d palette=256 rle=%d raw=%d" % (AW, AH, len(art_rle), AW * AH))

    # ---------------- emit header ----------------
    L = []
    L.append("// SPDX-License-Identifier: MIT")
    L.append("// Auto-generated by scripts/gen_sugar_assets.py -- DO NOT EDIT BY HAND.")
    L.append("// Aurora Night / Sugar theme assets: 8-bit alpha typography masks (PackBits RLE),")
    L.append("// RGBA icons/avatar/ornaments, and a 256-colour indexed mascot illustration.")
    L.append("#ifndef SHARKY_BOOT_MENU_SUGAR_H")
    L.append("#define SHARKY_BOOT_MENU_SUGAR_H")
    L.append("")
    L.append("#define SHARKY_SUGAR_MASK_MAX_W 1088u")
    L.append("#define SHARKY_SUGAR_ART_W %du" % AW)
    L.append("#define SHARKY_SUGAR_ART_H %du" % AH)
    L.append("")
    L.append("typedef struct {")
    L.append("  const SHARKY_GLYPH_RUN *Glyph;")
    L.append("  sharky_i32 X;")
    L.append("  sharky_i32 Y;")
    L.append("} SHARKY_SUGAR_GLYPH;")
    L.append("")
    L.append("typedef struct {")
    L.append("  sharky_u16 Width;")
    L.append("  sharky_u16 Height;")
    L.append("  const sharky_u8 *Pixels; /* RGBA8, row-major, no padding */")
    L.append("} SHARKY_SUGAR_RGBA_IMAGE;")
    L.append("")
    L.append("typedef struct {")
    L.append("  sharky_u16 Width;")
    L.append("  sharky_u16 Height;")
    L.append("  const sharky_u32 *Palette; /* 256 x 0xAARRGGBB */")
    L.append("  const sharky_u32 *RowOffsets;")
    L.append("  sharky_u32 DataSize;")
    L.append("  const sharky_u8 *Data;")
    L.append("} SHARKY_SUGAR_INDEXED_IMAGE;")
    L.append("")

    # masks
    for m in MASKS:
        emit_u32(L, "gSharkySugar%sOff" % m.name, m.offs)
    for m in MASKS:
        emit_bytes(L, "gSharkySugar%sData" % m.name, m.data)
        L.append("static const SHARKY_GLYPH_RUN gSharkySugar%s = { %du, %du, 0, %du, gSharkySugar%sOff, gSharkySugar%sData };"
                 % (m.name, m.w, m.h, len(m.data), m.name, m.name))
        L.append("static const SHARKY_SUGAR_GLYPH gSharkySugarGlyph%s = { &gSharkySugar%s, %d, %d };"
                 % (m.name, m.name, m.x, m.y))
        L.append("")
    L.append("#define SHARKY_SUGAR_HINT_COUNT 3u")
    L.append("static const sharky_i32 gSharkySugarHintBoxX[3] = { %d, %d, %d };"
             % (hint_boxes[0][0], hint_boxes[1][0], hint_boxes[2][0]))
    L.append("static const sharky_i32 gSharkySugarHintBoxW[3] = { %d, %d, %d };"
             % (hint_boxes[0][1], hint_boxes[1][1], hint_boxes[2][1]))
    L.append("#define SHARKY_SUGAR_HINT_Y 1378")
    L.append("#define SHARKY_SUGAR_HINT_H 64")
    L.append("#define SHARKY_SUGAR_PILL_X 690")
    L.append("#define SHARKY_SUGAR_PILL_Y 1272")
    L.append("#define SHARKY_SUGAR_PILL_W 700")
    L.append("#define SHARKY_SUGAR_PILL_H 72")
    L.append("")

    for nm, im in imgs.items():
        rgba = np.asarray(im.convert("RGBA"), dtype=np.uint8)
        emit_bytes(L, "gSharkySugar%sPx" % nm, rgba.tobytes())
        L.append("static const SHARKY_SUGAR_RGBA_IMAGE gSharkySugarImage%s = { %du, %du, gSharkySugar%sPx };"
                 % (nm, im.width, im.height, nm))
        L.append("")

    # mascot
    emit_u32(L, "gSharkySugarArtPalette", palette)
    emit_u32(L, "gSharkySugarArtRowOffsets", offs)
    emit_bytes(L, "gSharkySugarArtData", art_rle)
    L.append("static const SHARKY_SUGAR_INDEXED_IMAGE gSharkySugarArt = { %du, %du, gSharkySugarArtPalette, gSharkySugarArtRowOffsets, %du, gSharkySugarArtData };"
             % (AW, AH, len(art_rle)))
    L.append("")
    L.append("#endif /* SHARKY_BOOT_MENU_SUGAR_H */")
    text = "\n".join(L) + "\n"
    with open(args.out, "w", encoding="ascii", newline="\n") as f:
        f.write(text)
    print("wrote", args.out, len(text), "bytes")
    # print hint geometry for reference
    print("hint boxes:", hint_boxes)


if __name__ == "__main__":
    main()
