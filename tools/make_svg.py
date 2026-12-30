#!/usr/bin/env python3
"""生成 README 用的 SVG 图（图标 / 4 标签设置界面 / 8 种准星），与程序同一套造型。"""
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

def crosshair(cx, cy, r, style, color=GREEN, w=4, gap=10, dot=True):
    s = []
    def line(x0, y0, x1, y1):
        s.append(f'<line x1="{x0:.2f}" y1="{y0:.2f}" x2="{x1:.2f}" y2="{y1:.2f}" stroke="{color}" '
                 f'stroke-width="{w}" stroke-linecap="round"/>')
    if style == 0:
        line(cx-r, cy, cx-gap, cy); line(cx+gap, cy, cx+r, cy)
        line(cx, cy-r, cx, cy-gap); line(cx, cy+gap, cx, cy+r)
    elif style == 1:
        rr = r * 0.72
        s.append(f'<circle cx="{cx}" cy="{cy}" r="{rr:.2f}" fill="none" stroke="{color}" stroke-width="{w}"/>')
        t0 = rr + gap * 0.6 + 3
        if t0 < r:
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
            s.append(f'<circle cx="{cx+dx*d:.2f}" cy="{cy+dy*d:.2f}" r="{w*1.15+1.5:.2f}" fill="{color}"/>')
    elif style == 4:
        pts = f"{cx},{cy-r} {cx+r},{cy} {cx},{cy+r} {cx-r},{cy}"
        s.append(f'<polygon points="{pts}" fill="none" stroke="{color}" '
                 f'stroke-width="{w}" stroke-linejoin="round"/>')
    elif style == 5:  # T 型
        line(cx-r, cy, cx-gap, cy); line(cx+gap, cy, cx+r, cy)
        line(cx, cy+gap, cx, cy+r)
    elif style == 6:  # 纯圆点
        s.append(f'<circle cx="{cx}" cy="{cy}" r="{r*0.24+w*0.5:.2f}" fill="{color}"/>')
    else:  # 狙击 Mil-Dot
        line(cx-r, cy, cx-gap, cy); line(cx+gap, cy, cx+r, cy)
        line(cx, cy-r, cx, cy-gap); line(cx, cy+gap, cx, cy+r)
        th = max(2.2, r * 0.14)
        for k in (1, 2):
            d = gap + (r - gap) * (k / 3.0)
            line(cx-d, cy-th, cx-d, cy+th); line(cx+d, cy-th, cx+d, cy+th)
            line(cx-th, cy-d, cx+th, cy-d); line(cx-th, cy+d, cx+th, cy+d)
    if dot and style != 6:
        s.append(f'<circle cx="{cx}" cy="{cy}" r="{w*0.85+1.0:.2f}" fill="{color}"/>')
    return "".join(s)

def text(x, y, s, size=12, fill="#1D1D1F", weight="normal", anchor="start"):
    return (f'<text x="{x}" y="{y}" font-family="{FONT}" font-size="{size}" '
            f'font-weight="{weight}" fill="{fill}" text-anchor="{anchor}">{s}</text>')

def icon_svg():
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256">'
            f'<rect width="256" height="256" rx="58" fill="#101012"/>'
            f'{mark(128, 128, 56)}</svg>')

def styles_svg():
    names = ["十字", "圆环", "取景", "四点", "菱形", "T 型", "圆点", "狙击"]
    parts = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 960 400">',
             '<rect width="960" height="400" rx="24" fill="#101012"/>']
    for i, name in enumerate(names):
        col, row = i % 4, i // 4
        cx, cy = 120 + col * 240, 102 + row * 188
        parts.append(crosshair(cx, cy, 48, i, w=4.5, gap=6))
        parts.append(text(cx, cy + 78, name, 22, "#fff", anchor="middle"))
    parts.append("</svg>")
    return "".join(parts)

def settings_svg():
    W, H, pad = 420, 648, 22
    w = W - pad * 2
    sub, accent, bg, card, sep, seg = "#86868B", "#0071E3", "#F5F5F7", "#FFFFFF", "#E8E8ED", "#E9E9EE"
    p = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}">',
         f'<rect width="{W}" height="{H}" fill="{bg}"/>']
    # 头部
    p.append(f'<rect x="{pad}" y="12" width="38" height="38" rx="10" fill="#101012"/>')
    p.append(mark(pad + 19, 31, 9, w=1.9))
    p.append(text(pad + 49, 29, "准星工具", 20, weight="600"))
    p.append(text(pad + 49, 46, "极简屏幕叠加 · v1.1.0", 10.5, sub))
    p.append(f'<rect x="{W-pad-72}" y="16" width="72" height="26" rx="7" fill="{seg}"/>')
    p.append(text(W - pad - 36, 33, "自动主题", 10.5, anchor="middle"))
    # 标签栏
    p.append(f'<rect x="{pad}" y="60" width="{w}" height="32" rx="8" fill="{seg}"/>')
    tabs = ["准星", "帧率", "预设", "热键"]
    tw = w / 4
    for i, t in enumerate(tabs):
        x0 = pad + i * tw
        if i == 0:
            p.append(f'<rect x="{x0+2}" y="62" width="{tw-4}" height="28" rx="6" fill="{card}"/>')
        p.append(text(x0 + tw / 2, 80, t, 10, "#1D1D1F" if i == 0 else sub,
                      "600" if i == 0 else "normal", "middle"))
    # 预览卡
    y = 100
    p.append(f'<rect x="{pad}" y="{y}" width="{w}" height="102" rx="15" fill="#101012"/>')
    p.append(crosshair(W / 2, y + 51, 26, 0, w=3, gap=6))
    p.append(f'<rect x="{pad+10}" y="{y+10}" width="68" height="20" rx="8" fill="#ffffff" fill-opacity="0.16"/>')
    p.append(text(pad + 44, y + 24, "默认", 10.5, "#E5E5EA", anchor="middle"))
    p.append(f'<rect x="{pad+84}" y="{y+10}" width="46" height="18" rx="6" fill="#ffffff" fill-opacity="0.18"/>')
    p.append(f'<circle cx="{pad+92}" cy="{y+19}" r="2.5" fill="{GREEN}"/>')
    p.append(text(pad + 111, y + 23, "FPS", 10, "#E5E5EA", anchor="middle"))
    p.append(f'<rect x="{W-pad-102}" y="{y+70}" width="92" height="22" rx="11" fill="#ffffff" fill-opacity="0.2"/>')
    p.append(text(W - pad - 56, y + 85, "显示器 1/1", 10.5, "#fff", anchor="middle"))
    # 样式卡（4x2）
    y = 210
    p.append(f'<rect x="{pad}" y="{y}" width="{w}" height="104" rx="14" fill="{card}"/>')
    p.append(text(pad + 14, y + 19, "样式", 12.5, weight="600"))
    names = ["十字", "圆环", "取景", "四点", "菱形", "T 型", "圆点", "狙击"]
    gw = (w - 24) / 4
    for i, nm in enumerate(names):
        col, row = i % 4, i // 4
        x0, y0 = pad + 12 + col * gw, y + 26 + row * 37
        if i == 0:
            p.append(f'<rect x="{x0+3}" y="{y0+2}" width="{gw-6}" height="33" rx="8" fill="{seg}"/>')
        p.append(crosshair(x0 + gw / 2, y0 + 12.5, 8, i, accent if i == 0 else "#1D1D1F", w=1.8, gap=2.5))
        p.append(text(x0 + gw / 2, y0 + 32, nm, 10, accent if i == 0 else sub,
                      "600" if i == 0 else "normal", "middle"))
    # 滑杆卡
    y = 322
    p.append(f'<rect x="{pad}" y="{y}" width="{w}" height="134" rx="14" fill="{card}"/>')
    rows = [("大小", 26, 8, 80, "26"), ("线宽", 2, 1, 8, "2"),
            ("间隙", 6, 0, 30, "6"), ("透明度", 100, 10, 100, "100%")]
    for i, (label, v, lo, hi, val) in enumerate(rows):
        ry = y + 7 + i * 30
        ty = ry + 12
        p.append(text(pad + 14, ty + 4, label, 12.5))
        tx0, tx1 = pad + 82, W - pad - 58
        kx = tx0 + (v - lo) / (hi - lo) * (tx1 - tx0)
        p.append(f'<rect x="{tx0}" y="{ty-2}" width="{tx1-tx0}" height="4" rx="2" fill="#E3E3E8"/>')
        p.append(f'<rect x="{tx0}" y="{ty-2}" width="{kx-tx0}" height="4" rx="2" fill="{accent}"/>')
        p.append(f'<circle cx="{kx}" cy="{ty}" r="8.5" fill="#fff" stroke="#00000022"/>')
        p.append(text(W - pad - 12, ty + 4, val, 12.5, sub, anchor="end"))
        if i < 3:
            p.append(f'<line x1="{pad+14}" y1="{ry+27}" x2="{W-pad-14}" y2="{ry+27}" stroke="{sep}"/>')
    # 颜色 + 开关 + PNG
    y = 464
    p.append(f'<rect x="{pad}" y="{y}" width="{w}" height="146" rx="14" fill="{card}"/>')
    palette = ["#FFFFFF", "#1D1D1F", "#30D158", "#64D2FF", "#FFD60A", "#FF453A", "#FF9F0A", "#BF5AF2"]
    sw0 = pad + (w - 7 * 42) / 2
    for i, c in enumerate(palette):
        cx, cy = sw0 + i * 42, y + 22
        if i == 2:
            p.append(f'<circle cx="{cx}" cy="{cy}" r="14.5" fill="none" stroke="{accent}" stroke-width="2"/>')
        stroke = f' stroke="{sep}"' if i in (0, 1) else ""
        p.append(f'<circle cx="{cx}" cy="{cy}" r="11" fill="{c}"{stroke}/>')
    p.append(f'<line x1="{pad+14}" y1="{y+41}" x2="{W-pad-14}" y2="{y+41}" stroke="{sep}"/>')
    toggles = [("中心点", True), ("黑色描边", True), ("开镜隐藏", False), ("开火扩散", False)]
    for i, (label, on) in enumerate(toggles):
        col, row = i % 2, i // 2
        x, ty = pad + 14 + col * 182, y + 46 + row * 31
        p.append(text(x, ty + 18, label, 12.5))
        swx = x + 124
        p.append(f'<rect x="{swx}" y="{ty+2}" width="42" height="24" rx="12" fill="{"#34C759" if on else "#E3E3E8"}"/>')
        p.append(f'<circle cx="{swx+(30 if on else 12)}" cy="{ty+14}" r="9.5" fill="#fff"/>')
    p.append(f'<line x1="{pad+14}" y1="{y+109}" x2="{W-pad-14}" y2="{y+109}" stroke="{sep}"/>')
    p.append(f'<rect x="{pad+14}" y="{y+114}" width="84" height="24" rx="7" fill="{accent}" fill-opacity="0.12"/>')
    p.append(text(pad + 56, y + 130, "导入图片", 10.5, accent, anchor="middle"))
    p.append(text(pad + 106, y + 130, "支持透明 PNG / BMP / ICO", 10.5, sub))
    # 页脚
    p.append(text(pad, 632, "无联网 · 无遥测 · 不注入游戏进程", 10.5, sub))
    p.append(text(W - pad, 632, "恢复默认", 11.5, accent, anchor="end"))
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
