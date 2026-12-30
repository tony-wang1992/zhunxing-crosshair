#!/usr/bin/env python3
"""生成「准」图标 ICO 与 8 种准星预览图（与 C 代码同一套造型参数）。"""
from PIL import Image, ImageDraw, ImageFont
import glob, os, sys

ROOT = os.path.join(os.path.dirname(__file__), "..")

def _find_font(names):
    for n in names:
        hits = glob.glob(n)
        if hits:
            return hits[0]
    return names[0]

SANS = _find_font(["/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
                   "C:/Windows/Fonts/msyh.ttc", "C:/Windows/Fonts/simhei.ttf"])
SANS_B = _find_font(["/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc",
                     "C:/Windows/Fonts/msyhbd.ttc", "C:/Windows/Fonts/simhei.ttf"])

def font(size, bold=False):
    return ImageFont.truetype(SANS_B if bold else SANS, size)

def draw_mark(d, cx, cy, r, color=(255, 255, 255, 255), w=None):
    w = w or max(2, int(r * 0.16))
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=color, width=w)
    t0, t1 = r * 1.22, r * 1.58
    for dx, dy in [(0, -1), (0, 1), (-1, 0), (1, 0)]:
        d.line([cx + dx * t0, cy + dy * t0, cx + dx * t1, cy + dy * t1], fill=color, width=w)
        for px, py in [(cx + dx * t0, cy + dy * t0), (cx + dx * t1, cy + dy * t1)]:
            d.ellipse([px - w / 2, py - w / 2, px + w / 2, py + w / 2], fill=color)
    dr = r * 0.17
    d.ellipse([cx - dr, cy - dr, cx + dr, cy + dr], fill=color)

def make_icon():
    ss = 4
    img = Image.new("RGBA", (256 * ss, 256 * ss), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([0, 0, 256 * ss - 1, 256 * ss - 1],
                        radius=58 * ss, fill=(16, 16, 18, 255))
    draw_mark(d, 128 * ss, 128 * ss, 56 * ss)
    img = img.resize((256, 256), Image.LANCZOS)
    img.save(os.path.join(ROOT, "src", "icon.png"))
    img.save(os.path.join(ROOT, "src", "icon.ico"),
             sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])

def crosshair(d, cx, cy, r, style, color, w=5, gap=12, dot=True):
    def line(x0, y0, x1, y1):
        d.line([x0, y0, x1, y1], fill=color, width=w)
        for px, py in [(x0, y0), (x1, y1)]:
            d.ellipse([px - w / 2, py - w / 2, px + w / 2, py + w / 2], fill=color)
    if style == 0:
        line(cx - r, cy, cx - gap, cy); line(cx + gap, cy, cx + r, cy)
        line(cx, cy - r, cx, cy - gap); line(cx, cy + gap, cx, cy + r)
    elif style == 1:
        rr = r * 0.72
        d.ellipse([cx - rr, cy - rr, cx + rr, cy + rr], outline=color, width=w)
        t0 = rr + gap * 0.6 + 4
        if t0 < r:
            line(cx - r, cy, cx - t0, cy); line(cx + t0, cy, cx + r, cy)
            line(cx, cy - r, cx, cy - t0); line(cx, cy + t0, cx, cy + r)
    elif style == 2:
        arm = r * 0.48
        for sx, sy in [(-1, -1), (1, -1), (1, 1), (-1, 1)]:
            x, y = cx + sx * r, cy + sy * r
            line(x, y - sy * arm, x, y); line(x - sx * arm, y, x, y)
    elif style == 3:
        dist = gap + r * 0.55
        dr = w * 1.15 + 2
        for dx, dy in [(-1, 0), (1, 0), (0, -1), (0, 1)]:
            px, py = cx + dx * dist, cy + dy * dist
            d.ellipse([px - dr, py - dr, px + dr, py + dr], fill=color)
    elif style == 4:
        pts = [(cx, cy - r), (cx + r, cy), (cx, cy + r), (cx - r, cy)]
        d.line(pts + [pts[0]], fill=color, width=w, joint="curve")
    elif style == 5:
        line(cx - r, cy, cx - gap, cy); line(cx + gap, cy, cx + r, cy)
        line(cx, cy + gap, cx, cy + r)
    elif style == 6:
        dr = r * 0.24 + w * 0.5
        d.ellipse([cx - dr, cy - dr, cx + dr, cy + dr], fill=color)
    else:
        line(cx - r, cy, cx - gap, cy); line(cx + gap, cy, cx + r, cy)
        line(cx, cy - r, cx, cy - gap); line(cx, cy + gap, cx, cy + r)
        th = max(3, r * 0.14)
        for k in (1, 2):
            dist = gap + (r - gap) * (k / 3.0)
            line(cx - dist, cy - th, cx - dist, cy + th)
            line(cx + dist, cy - th, cx + dist, cy + th)
            line(cx - th, cy - dist, cx + th, cy - dist)
            line(cx - th, cy + dist, cx + th, cy + dist)
    if dot and style != 6:
        dr = w * 0.85 + 1.5
        d.ellipse([cx - dr, cy - dr, cx + dr, cy + dr], fill=color)

def make_preview():
    names = ["十字", "圆环", "取景", "四点", "菱形", "T 型", "圆点", "狙击"]
    green = (48, 209, 88, 255)
    sheet = Image.new("RGB", (960, 400), (16, 16, 18))
    d = ImageDraw.Draw(sheet, "RGBA")
    for i, name in enumerate(names):
        col, row = i % 4, i // 4
        cx, cy = 120 + col * 240, 102 + row * 188
        crosshair(d, cx, cy, 48, i, green, w=5, gap=6)
        d.text((cx, cy + 78), name, font=font(22), fill=(255, 255, 255), anchor="mm")
    sheet.save(os.path.join(ROOT, "dist", "设计预览-八种准星.png"))

if __name__ == "__main__":
    os.makedirs(os.path.join(ROOT, "dist"), exist_ok=True)
    make_icon()
    if "--icon-only" not in sys.argv:
        make_preview()
    print("assets ok")
