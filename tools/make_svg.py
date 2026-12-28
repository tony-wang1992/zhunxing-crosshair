#!/usr/bin/env python3
"""生成 README 用的 SVG 图（图标 / 设置界面 / 五种准星），与程序同一套造型。"""
import os

DOCS = os.path.join(os.path.dirname(__file__), "..", "docs")
FONT = "'Microsoft YaHei UI','PingFang SC','Noto Sans CJK SC',sans-serif"
GREEN = "#30D158"

def mark(cx, cy, r, color="#fff", w=None):
    w = w or r * 0.16
    s = [f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="none" stroke="{color}" stroke-width="{w}"/>']
    for dx, dy in [(0, -1), (0, 1), (-1, 0), (1, 0)]:
        s.append(f'<line x1="{cx+dx*r*1.22}" y1="{cy+dy*r*1.22}" x2="{cx+dx*r*1.58}" '
                 f'y2="{cy+dy*r*1.58}" stroke="{color}" stroke-width="{w}" stroke-linecap="round"/>')
    s.append(f'<circle cx="{cx}" cy="{cy}" r="{r*0.17}" fill="{color}"/>')
    return "".join(s)

def crosshair(cx, cy, r, style, color=GREEN, w=4, gap=10):
    s = []
    def line(x0, y0, x1, y1):
        s.append(f'<line x1="{x0}" y1="{y0}" x2="{x1}" y2="{y1}" stroke="{color}" '
                 f'stroke-width="{w}" stroke-linecap="round"/>')
    if style == 0:
        line(cx-r, cy, cx-gap, cy); line(cx+gap, cy, cx+r, cy)
        line(cx, cy-r, cx, cy-gap); line(cx, cy+gap, cx, cy+r)
    elif style == 1:
        rr = r * 0.72
        s.append(f'<circle cx="{cx}" cy="{cy}" r="{rr}" fill="none" stroke="{color}" stroke-width="{w}"/>')
        t0 = rr + gap * 0.6 + 3
        line(cx-r, cy, cx-t0, cy); line(cx+t0, cy, cx+r, cy)
        line(cx, cy-r, cx, cy-t0); line(cx, cy+t0, cx, cy+r)
    elif style == 2:
        arm = r * 0.48
        for sx, sy in [(-1, -1), (1, -1), (1, 1), (-1, 1)]:
            x, y = cx + sx * r, cy + sy * r
            line(x, y - sy * arm, x, y); line(x - sx * arm, y, x, y)
    elif style == 3:
        d = gap + r * 0.55
        for dx, dy in [(-1, 0), (1, 0), (0, -1), (0, 1)]:
            s.append(f'<circle cx="{cx+dx*d}" cy="{cy+dy*d}" r="{w*1.15+1.5}" fill="{color}"/>')
    else:
        pts = f"{cx},{cy-r} {cx+r},{cy} {cx},{cy+r} {cx-r},{cy}"
        s.append(f'<polygon points="{pts}" fill="none" stroke="{color}" '
                 f'stroke-width="{w}" stroke-linejoin="round"/>')
    s.append(f'<circle cx="{cx}" cy="{cy}" r="{w*0.85+1.2}" fill="{color}"/>')
    return "".join(s)

def text(x, y, s, size=13, fill="#1D1D1F", weight="normal", anchor="start"):
    return (f'<text x="{x}" y="{y}" font-family="{FONT}" font-size="{size}" '
            f'font-weight="{weight}" fill="{fill}" text-anchor="{anchor}">{s}</text>')

def icon_svg():
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256">'
            f'<rect width="256" height="256" rx="58" fill="#101012"/>'
            f'{mark(128, 128, 56)}</svg>')

def styles_svg():
    names = ["十字", "圆环", "取景", "四点", "菱形"]
    parts = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 300">',
             '<rect width="1000" height="300" rx="24" fill="#101012"/>']
    for i, name in enumerate(names):
        cx = 100 + i * 200
        parts.append(crosshair(cx, 130, 62, i, w=5, gap=16))
        parts.append(text(cx, 248, name, 26, "#fff", anchor="middle"))
    parts.append("</svg>")
    return "".join(parts)

def settings_svg():
    p = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 400 702">',
         '<rect width="400" height="702" fill="#F5F5F7"/>']
    pad, sub, accent = 24, "#86868B", "#0071E3"
    # 头部
    p.append(f'<rect x="{pad}" y="20" width="46" height="46" rx="13" fill="#101012"/>')
    p.append(mark(pad + 23, 43, 11, w=2.2))
    p.append(text(pad + 60, 42, "准星工具", 23, weight="600"))
    p.append(text(pad + 60, 62, "极简屏幕叠加", 12, sub))
    p.append(text(400 - pad, 40, "v1.0", 12, sub, anchor="end"))
    # 预览卡
    p.append(f'<rect x="{pad}" y="84" width="352" height="124" rx="18" fill="#101012"/>')
    p.append(crosshair(200, 146, 26, 0, w=3.5, gap=7))
    p.append(f'<rect x="{400-pad-104}" y="172" width="92" height="24" rx="12" fill="#ffffff" fill-opacity="0.2"/>')
    p.append(text(400 - pad - 58, 188, "显示器 1/1", 11, "#fff", anchor="middle"))
    # 样式卡
    y = 220
    p.append(f'<rect x="{pad}" y="{y}" width="352" height="92" rx="18" fill="#fff"/>')
    p.append(text(pad + 16, y + 24, "样式", 13, weight="600"))
    p.append(f'<rect x="{pad+14}" y="{y+32}" width="324" height="48" rx="11" fill="#E9E9EE"/>')
    names = ["十字", "圆环", "取景", "四点", "菱形"]
    segw = 324 / 5
    for i, name in enumerate(names):
        x0 = pad + 14 + i * segw
        if i == 0:
            p.append(f'<rect x="{x0+3}" y="{y+35}" width="{segw-6}" height="42" rx="9" fill="#fff"/>')
        p.append(crosshair(x0 + segw / 2, y + 49, 11, i, "#1D1D1F", w=2.4, gap=5))
        p.append(text(x0 + segw / 2, y + 74, name, 11,
                      "#1D1D1F" if i == 0 else sub,
                      "600" if i == 0 else "normal", "middle"))
    # 滑杆卡
    y = 324
    p.append(f'<rect x="{pad}" y="{y}" width="352" height="172" rx="18" fill="#fff"/>')
    rows = [("大小", 26, 8, 80, "26"), ("线宽", 2, 1, 8, "2"),
            ("间隙", 6, 0, 30, "6"), ("透明度", 100, 10, 100, "100%")]
    for i, (label, v, lo, hi, val) in enumerate(rows):
        ry = y + 16 + i * 40
        p.append(text(pad + 16, ry + 19, label, 13))
        tx0, tx1, ty = pad + 86, 400 - pad - 52, ry + 14
        p.append(f'<rect x="{tx0}" y="{ty-2}" width="{tx1-tx0}" height="4" rx="2" fill="#E3E3E8"/>')
        kx = tx0 + (v - lo) / (hi - lo) * (tx1 - tx0)
        if kx > tx0:
            p.append(f'<rect x="{tx0}" y="{ty-2}" width="{kx-tx0}" height="4" rx="2" fill="{accent}"/>')
        p.append(f'<circle cx="{kx}" cy="{ty}" r="10" fill="#fff" stroke="#00000022"/>')
        p.append(text(400 - pad - 8, ry + 19, val, 13, sub, anchor="end"))
        if i < 3:
            p.append(f'<line x1="{pad+16}" y1="{ry+36}" x2="{400-pad-16}" y2="{ry+36}" stroke="#E8E8ED"/>')
    # 颜色 + 开关卡
    y = 508
    p.append(f'<rect x="{pad}" y="{y}" width="352" height="148" rx="18" fill="#fff"/>')
    palette = ["#FFFFFF", "#1D1D1F", "#30D158", "#64D2FF",
               "#FFD60A", "#FF453A", "#FF9F0A", "#BF5AF2"]
    for i, c in enumerate(palette):
        cx, cy = pad + 30 + i * 40, y + 27
        if i == 2:
            p.append(f'<circle cx="{cx}" cy="{cy}" r="15.5" fill="none" stroke="{accent}" stroke-width="2"/>')
        stroke = ' stroke="#E8E8ED"' if i == 0 else ""
        p.append(f'<circle cx="{cx}" cy="{cy}" r="12" fill="{c}"{stroke}/>')
    toggles = [("中心点", True), ("描边", True), ("开镜隐藏", False), ("开机自启", False)]
    for i, (label, on) in enumerate(toggles):
        col, row = i % 2, i // 2
        x = pad + 14 + col * 172
        ty = y + 56 + row * 44
        p.append(text(x, ty + 23, label, 13))
        swx = x + 110
        p.append(f'<rect x="{swx}" y="{ty+4}" width="46" height="28" rx="14" '
                 f'fill="{"#34C759" if on else "#E3E3E8"}"/>')
        kx = swx + 31 if on else swx + 15
        p.append(f'<circle cx="{kx}" cy="{ty+18}" r="12" fill="#fff"/>')
    p.append(text(pad, 672, "Ctrl+Alt+Shift+X 设置 · H 隐藏 · C 回中", 11, sub))
    p.append(text(400 - pad, 672, "恢复默认", 12, accent, anchor="end"))
    p.append("</svg>")
    return "".join(p)

if __name__ == "__main__":
    os.makedirs(DOCS, exist_ok=True)
    for name, content in [("icon.svg", icon_svg()),
                          ("styles.svg", styles_svg()),
                          ("settings.svg", settings_svg())]:
        with open(os.path.join(DOCS, name), "w", encoding="utf-8") as f:
            f.write(content)
    print("svg ok")
