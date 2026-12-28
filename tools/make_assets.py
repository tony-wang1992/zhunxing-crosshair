#!/usr/bin/env python3
"""生成「准」图标 ICO 与设计预览图（与 C 代码同一套造型参数）。"""
from PIL import Image, ImageDraw, ImageFont
import math, os

ROOT = os.path.join(os.path.dirname(__file__), "..")
import glob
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
    """图标标记：细环 + 四向刻度 + 中心点。"""
    w = w or max(2, int(r * 0.16))
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=color, width=w)
    t0, t1 = r * 1.22, r * 1.58
    for dx, dy in [(0, -1), (0, 1), (-1, 0), (1, 0)]:
        d.line([cx + dx * t0, cy + dy * t0, cx + dx * t1, cy + dy * t1],
               fill=color, width=w)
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
    else:
        pts = [(cx, cy - r), (cx + r, cy), (cx, cy + r), (cx - r, cy)]
        d.line(pts + [pts[0]], fill=color, width=w, joint="curve")
    if dot:
        dr = w * 0.85 + 1.5
        d.ellipse([cx - dr, cy - dr, cx + dr, cy + dr], fill=color)

def rr(d, box, radius, fill):
    d.rounded_rectangle(box, radius=radius, fill=fill)

def make_preview():
    """设置界面设计预览（按 C 代码布局参数 1:1 还原，2x 渲染）。"""
    k = 2
    W, H = 400 * k, 702 * k
    img = Image.new("RGB", (W, H), (245, 245, 247))
    d = ImageDraw.Draw(img, "RGBA")
    pad = 24 * k
    green = (48, 209, 88, 255)
    text, sub = (29, 29, 31), (134, 134, 139)
    accent = (0, 113, 227)

    # 头部
    rr(d, [pad, 20 * k, pad + 46 * k, 66 * k], 13 * k, (16, 16, 18))
    draw_mark(d, pad + 23 * k, 43 * k, 11 * k, w=4)
    d.text((pad + 60 * k, 17 * k), "准星工具", font=font(23 * k, True), fill=text)
    d.text((pad + 60 * k, 50 * k), "极简屏幕叠加", font=font(12 * k), fill=sub)
    d.text((W - pad, 26 * k), "v1.0", font=font(12 * k), fill=sub, anchor="ra")

    # 预览卡
    rr(d, [pad, 84 * k, W - pad, 208 * k], 18 * k, (16, 16, 18))
    crosshair(d, W / 2, 146 * k, 26 * k, 0, green, w=4, gap=6 * k)
    rr(d, [W - pad - 104 * k, 172 * k, W - pad - 12 * k, 196 * k], 12 * k, (255, 255, 255, 51))
    d.text((W - pad - 58 * k, 184 * k), "显示器 1/1", font=font(11 * k),
           fill=(255, 255, 255), anchor="mm")

    # 样式卡
    y = 220 * k
    rr(d, [pad, y, W - pad, y + 92 * k], 18 * k, (255, 255, 255))
    d.text((pad + 16 * k, y + 7 * k), "样式", font=font(13 * k, True), fill=text)
    seg = [pad + 14 * k, y + 32 * k, W - pad - 14 * k, y + 80 * k]
    rr(d, seg, 11 * k, (233, 233, 238))
    names = ["十字", "圆环", "取景", "四点", "菱形"]
    segw = (seg[2] - seg[0]) / 5
    for i, name in enumerate(names):
        x0 = seg[0] + i * segw
        if i == 0:
            rr(d, [x0 + 3 * k, seg[1] + 3 * k, x0 + segw - 3 * k, seg[3] - 3 * k],
               9 * k, (255, 255, 255))
        crosshair(d, x0 + segw / 2, seg[1] + 17 * k, 11 * k, i,
                  (29, 29, 31, 255), w=3, gap=7)
        d.text((x0 + segw / 2, seg[3] - 10 * k), name, font=font(11 * k, i == 0),
               fill=text if i == 0 else sub, anchor="mm")

    # 滑杆卡
    y = 324 * k
    rr(d, [pad, y, W - pad, y + 172 * k], 18 * k, (255, 255, 255))
    rows = [("大小", 26, 8, 80, "26"), ("线宽", 2, 1, 8, "2"),
            ("间隙", 6, 0, 30, "6"), ("透明度", 100, 10, 100, "100%")]
    for i, (label, v, lo, hi, val) in enumerate(rows):
        ry = y + (16 + i * 40) * k
        d.text((pad + 16 * k, ry + 14 * k), label, font=font(13 * k), fill=text, anchor="lm")
        tx0, tx1, ty = pad + 86 * k, W - pad - 52 * k, ry + 14 * k
        rr(d, [tx0, ty - 2 * k, tx1, ty + 2 * k], 2 * k, (227, 227, 232))
        kx = tx0 + (v - lo) / (hi - lo) * (tx1 - tx0)
        if kx > tx0:
            rr(d, [tx0, ty - 2 * k, kx, ty + 2 * k], 2 * k, accent)
        d.ellipse([kx - 10 * k, ty - 10 * k, kx + 10 * k, ty + 10 * k],
                  fill=(255, 255, 255), outline=(0, 0, 0, 30))
        d.text((W - pad - 8 * k, ry + 14 * k), val, font=font(13 * k), fill=sub, anchor="rm")
        if i < 3:
            d.line([pad + 16 * k, ry + 36 * k, W - pad - 16 * k, ry + 36 * k],
                   fill=(232, 232, 237), width=k)

    # 颜色 + 开关卡
    y = 508 * k
    rr(d, [pad, y, W - pad, y + 148 * k], 18 * k, (255, 255, 255))
    palette = [(255, 255, 255), (29, 29, 31), (48, 209, 88), (100, 210, 255),
               (255, 214, 10), (255, 69, 58), (255, 159, 10), (191, 90, 242)]
    for i, c in enumerate(palette):
        cx, cy = pad + (30 + i * 40) * k, y + 27 * k
        if i == 2:
            d.ellipse([cx - 15.5 * k, cy - 15.5 * k, cx + 15.5 * k, cy + 15.5 * k],
                      outline=accent, width=2 * k)
        d.ellipse([cx - 12 * k, cy - 12 * k, cx + 12 * k, cy + 12 * k], fill=c,
                  outline=(232, 232, 237) if i == 0 else None)
    toggles = [("中心点", True), ("描边", True), ("开镜隐藏", False), ("开机自启", False)]
    for i, (label, on) in enumerate(toggles):
        col, row = i % 2, i // 2
        x = pad + (14 + col * 172) * k
        ty = y + (56 + row * 44) * k
        d.text((x, ty + 18 * k), label, font=font(13 * k), fill=text, anchor="lm")
        sw = [x + 110 * k, ty + 4 * k, x + 156 * k, ty + 32 * k]
        rr(d, sw, 14 * k, (52, 199, 89) if on else (227, 227, 232))
        kx = sw[2] - 15 * k if on else sw[0] + 15 * k
        d.ellipse([kx - 12 * k, ty + 6 * k, kx + 12 * k, ty + 30 * k], fill=(255, 255, 255))

    d.text((pad, 668 * k), "Ctrl+Alt+Shift+X 设置 · H 隐藏 · C 回中",
           font=font(11 * k), fill=sub, anchor="lm")
    d.text((W - pad, 668 * k), "恢复默认", font=font(12 * k), fill=accent, anchor="rm")
    img.save(os.path.join(ROOT, "dist", "设计预览-设置界面.png"))

    # 五种准星样式图
    sheet = Image.new("RGB", (1000, 300), (16, 16, 18))
    d = ImageDraw.Draw(sheet, "RGBA")
    for i, name in enumerate(names):
        cx = 100 + i * 200
        crosshair(d, cx, 130, 62, i, green, w=5, gap=16)
        d.text((cx, 240), name, font=font(26), fill=(255, 255, 255), anchor="mm")
    sheet.save(os.path.join(ROOT, "dist", "设计预览-五种准星.png"))

if __name__ == "__main__":
    import sys
    os.makedirs(os.path.join(ROOT, "dist"), exist_ok=True)
    make_icon()
    if "--icon-only" not in sys.argv:
        make_preview()
    print("assets ok")
