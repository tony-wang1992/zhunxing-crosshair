/*
 * 准星工具 — 十字准星叠加
 * 纯 C17 + Win32 / GDI+ 原生实现。无联网、无遥测、无注入。
 * 透明置顶、鼠标穿透的叠加窗口 + 中文极简设置界面。
 */
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>


/* ---------------- 配置 ---------------- */
typedef struct {
    int style;        /* 0十字 1圆环 2取景 3四点 4菱形 */
    int size;         /* 准星半径 px 8..80 */
    int thickness;    /* 线宽 1..8 */
    int gap;          /* 中心间隙 0..30 */
    int opacity;      /* 10..100 */
    int color;        /* 色板下标 */
    int centerDot;
    int outline;
    int hideOnAds;
    int monitor;
    int dx, dy;       /* 相对屏幕中心的偏移 */
} Config;

static Config cfg = {0, 26, 2, 6, 100, 2, 1, 1, 0, 0, 0, 0};

/* Apple 系统色板 */
static const DWORD palette[] = {
    0xFFFFFFFF, /* 白 */
    0xFF1D1D1F, /* 黑 */
    0xFF30D158, /* 绿 */
    0xFF64D2FF, /* 青 */
    0xFFFFD60A, /* 黄 */
    0xFFFF453A, /* 红 */
    0xFFFF9F0A, /* 橙 */
    0xFFBF5AF2, /* 紫 */
};
#define PALETTE_N 8
static const wchar_t *styleNames[] = {L"十字", L"圆环", L"取景", L"四点", L"菱形"};
#define STYLE_N 5

static HINSTANCE g_inst;
static HWND g_overlay, g_settings;
static ULONG_PTR g_gdiplus;
static int g_visible = 1;
static int g_adsHidden = 0;
static wchar_t g_iniPath[MAX_PATH];
static RECT g_monitors[16];
static int g_monitorCount = 1;

#define WM_TRAY (WM_APP + 1)
#define HK_SETTINGS 1
#define HK_HIDE 2
#define HK_CENTER 3
#define HK_MONITOR 4
#define HK_LEFT 5
#define HK_RIGHT 6
#define HK_UP 7
#define HK_DOWN 8
#define TRAY_ID 1
#define TIMER_ADS 1

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* ---------------- 配置读写 ---------------- */
static void config_path(void) {
    GetModuleFileNameW(NULL, g_iniPath, MAX_PATH);
    wchar_t *slash = wcsrchr(g_iniPath, L'\\');
    if (slash) wcscpy(slash + 1, L"zhun.ini");
}

static void config_load(void) {
    config_path();
    cfg.style     = clampi(GetPrivateProfileIntW(L"zhun", L"style", cfg.style, g_iniPath), 0, STYLE_N - 1);
    cfg.size      = clampi(GetPrivateProfileIntW(L"zhun", L"size", cfg.size, g_iniPath), 8, 80);
    cfg.thickness = clampi(GetPrivateProfileIntW(L"zhun", L"thickness", cfg.thickness, g_iniPath), 1, 8);
    cfg.gap       = clampi(GetPrivateProfileIntW(L"zhun", L"gap", cfg.gap, g_iniPath), 0, 30);
    cfg.opacity   = clampi(GetPrivateProfileIntW(L"zhun", L"opacity", cfg.opacity, g_iniPath), 10, 100);
    cfg.color     = clampi(GetPrivateProfileIntW(L"zhun", L"color", cfg.color, g_iniPath), 0, PALETTE_N - 1);
    cfg.centerDot = GetPrivateProfileIntW(L"zhun", L"centerDot", cfg.centerDot, g_iniPath) != 0;
    cfg.outline   = GetPrivateProfileIntW(L"zhun", L"outline", cfg.outline, g_iniPath) != 0;
    cfg.hideOnAds = GetPrivateProfileIntW(L"zhun", L"hideOnAds", cfg.hideOnAds, g_iniPath) != 0;
    cfg.monitor   = GetPrivateProfileIntW(L"zhun", L"monitor", 0, g_iniPath);
    cfg.dx        = clampi(GetPrivateProfileIntW(L"zhun", L"dx", 0, g_iniPath), -2000, 2000);
    cfg.dy        = clampi(GetPrivateProfileIntW(L"zhun", L"dy", 0, g_iniPath), -2000, 2000);
}

static void config_save(void) {
    wchar_t buf[32];
    struct { const wchar_t *k; int v; } items[] = {
        {L"style", cfg.style}, {L"size", cfg.size}, {L"thickness", cfg.thickness},
        {L"gap", cfg.gap}, {L"opacity", cfg.opacity}, {L"color", cfg.color},
        {L"centerDot", cfg.centerDot}, {L"outline", cfg.outline},
        {L"hideOnAds", cfg.hideOnAds}, {L"monitor", cfg.monitor},
        {L"dx", cfg.dx}, {L"dy", cfg.dy},
    };
    for (size_t i = 0; i < sizeof(items) / sizeof(items[0]); i++) {
        swprintf(buf, 32, L"%d", items[i].v);
        WritePrivateProfileStringW(L"zhun", items[i].k, buf, g_iniPath);
    }
}

/* ---------------- 显示器 ---------------- */
static BOOL CALLBACK monitor_cb(HMONITOR mon, HDC dc, LPRECT rc, LPARAM lp) {
    (void)mon; (void)dc; (void)lp;
    if (g_monitorCount < 16) g_monitors[g_monitorCount++] = *rc;
    return TRUE;
}
static void monitors_refresh(void) {
    g_monitorCount = 0;
    EnumDisplayMonitors(NULL, NULL, monitor_cb, 0);
    if (g_monitorCount == 0) {
        g_monitors[0] = (RECT){0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
        g_monitorCount = 1;
    }
    cfg.monitor = clampi(cfg.monitor, 0, g_monitorCount - 1);
}

/* ---------------- 准星绘制（原创矢量造型） ---------------- */
static DWORD argb_alpha(DWORD c, int opacityPct) {
    DWORD a = (c >> 24) & 0xFF;
    a = a * (DWORD)opacityPct / 100;
    return (a << 24) | (c & 0x00FFFFFF);
}

/* 在 (cx,cy) 以半径 r 绘制当前样式；penW 为线宽 */
static void draw_crosshair(GpGraphics *g, float cx, float cy, float r, float penW,
                           DWORD color, int style, float gap, int centerDot, int outline) {
    GdipSetSmoothingMode(g, SmoothingModeAntiAlias);
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 0 && !outline) continue;
        DWORD c = (pass == 0) ? argb_alpha(0xFF000000, 55) : color;
        float w = (pass == 0) ? penW + 2.0f : penW;
        GpPen *pen = NULL;
        GdipCreatePen1(c, w, UnitPixel, &pen);
        GdipSetPenStartCap(pen, LineCapRound);
        GdipSetPenEndCap(pen, LineCapRound);
        GdipSetPenLineJoin(pen, LineJoinRound);

        switch (style) {
        case 0: /* 十字：四向短线 + 中心留白 */
            GdipDrawLine(g, pen, cx - r, cy, cx - gap, cy);
            GdipDrawLine(g, pen, cx + gap, cy, cx + r, cy);
            GdipDrawLine(g, pen, cx, cy - r, cx, cy - gap);
            GdipDrawLine(g, pen, cx, cy + gap, cx, cy + r);
            break;
        case 1: { /* 圆环：细环 + 环外四刻度 */
            float rr = r * 0.72f;
            GdipDrawEllipse(g, pen, cx - rr, cy - rr, rr * 2, rr * 2);
            float t0 = rr + gap * 0.6f + 2;
            GdipDrawLine(g, pen, cx - r, cy, cx - t0, cy);
            GdipDrawLine(g, pen, cx + t0, cy, cx + r, cy);
            GdipDrawLine(g, pen, cx, cy - r, cx, cy - t0);
            GdipDrawLine(g, pen, cx, cy + t0, cx, cy + r);
            break;
        }
        case 2: { /* 取景：四角括号，借相机对焦框的克制感 */
            float arm = r * 0.48f;
            float x0 = cx - r, x1 = cx + r, y0 = cy - r, y1 = cy + r;
            GdipDrawLine(g, pen, x0, y0 + arm, x0, y0); GdipDrawLine(g, pen, x0, y0, x0 + arm, y0);
            GdipDrawLine(g, pen, x1 - arm, y0, x1, y0); GdipDrawLine(g, pen, x1, y0, x1, y0 + arm);
            GdipDrawLine(g, pen, x1, y1 - arm, x1, y1); GdipDrawLine(g, pen, x1, y1, x1 - arm, y1);
            GdipDrawLine(g, pen, x0 + arm, y1, x0, y1); GdipDrawLine(g, pen, x0, y1, x0, y1 - arm);
            break;
        }
        case 3: { /* 四点：只有四个呼吸点 */
            float d = gap + r * 0.55f;
            float dr = penW * 1.15f + 1.2f;
            GpSolidFill *fill = NULL;
            GdipCreateSolidFill(c, &fill);
            const float pts[4][2] = {{cx - d, cy}, {cx + d, cy}, {cx, cy - d}, {cx, cy + d}};
            for (int i = 0; i < 4; i++)
                GdipFillEllipse(g, (GpBrush *)fill, pts[i][0] - dr, pts[i][1] - dr, dr * 2, dr * 2);
            GdipDeleteBrush((GpBrush *)fill);
            break;
        }
        default: { /* 菱形 */
            GpPointF pts[4] = {{cx, cy - r}, {cx + r, cy}, {cx, cy + r}, {cx - r, cy}};
            GdipDrawPolygon(g, pen, pts, 4);
            break;
        }
        }
        if (centerDot) {
            float dr = penW * 0.85f + 0.8f;
            GpSolidFill *fill = NULL;
            GdipCreateSolidFill(c, &fill);
            GdipFillEllipse(g, (GpBrush *)fill, cx - dr, cy - dr, dr * 2, dr * 2);
            GdipDeleteBrush((GpBrush *)fill);
        }
        GdipDeletePen(pen);
    }
}

/* ---------------- 叠加窗口 ---------------- */
static void overlay_update(void) {
    if (!g_overlay) return;
    monitors_refresh();
    RECT mon = g_monitors[cfg.monitor];
    int pad = 12;
    int w = cfg.size * 2 + pad * 2;
    int cx = (mon.left + mon.right) / 2 + cfg.dx;
    int cy = (mon.top + mon.bottom) / 2 + cfg.dy;

    HDC screen = GetDC(NULL);
    HDC mem = CreateCompatibleDC(screen);
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -w;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void *bits = NULL;
    HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HGDIOBJ old = SelectObject(mem, bmp);

    GpGraphics *g = NULL;
    GdipCreateFromHDC(mem, &g);
    GdipSetCompositingMode(g, CompositingModeSourceOver);
    draw_crosshair(g, w / 2.0f, w / 2.0f, (float)cfg.size, (float)cfg.thickness,
                   argb_alpha(palette[cfg.color], cfg.opacity),
                   cfg.style, (float)cfg.gap, cfg.centerDot, cfg.outline);
    GdipDeleteGraphics(g);

    POINT dst = {cx - w / 2, cy - w / 2};
    SIZE sz = {w, w};
    POINT src = {0, 0};
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(g_overlay, screen, &dst, &sz, mem, &src, 0, &blend, ULW_ALPHA);

    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(NULL, screen);

    ShowWindow(g_overlay, (g_visible && !g_adsHidden) ? SW_SHOWNOACTIVATE : SW_HIDE);
    SetWindowPos(g_overlay, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

/* ---------------- 设置界面（苹果极简风，自绘） ---------------- */
#define COL_BG      0xFFF5F5F7
#define COL_CARD    0xFFFFFFFF
#define COL_TEXT    0xFF1D1D1F
#define COL_SUB     0xFF86868B
#define COL_SEP     0xFFE8E8ED
#define COL_ACCENT  0xFF0071E3
#define COL_GREEN   0xFF34C759
#define COL_TRACK   0xFFE3E3E8
#define COL_SEG_BG  0xFFE9E9EE
#define COL_PREVIEW 0xFF101012

static float g_scale = 1.0f;
static int S(float v) { return (int)(v * g_scale + 0.5f); }

typedef struct {
    RECT preview, styleCard, seg, sliderCard, bottomCard;
    RECT slider[4];      /* 滑杆轨道区域 */
    RECT swatch[PALETTE_N];
    RECT toggle[4];
    RECT monitorPill, resetBtn;
} Layout;

static Layout layout_calc(int cw) {
    Layout L; memset(&L, 0, sizeof(L));
    int pad = S(24), w = cw - pad * 2, y = S(84);
    L.preview = (RECT){pad, y, pad + w, y + S(124)}; y += S(124 + 12);
    L.styleCard = (RECT){pad, y, pad + w, y + S(92)};
    L.seg = (RECT){pad + S(14), y + S(32), pad + w - S(14), y + S(32 + 48)};
    y += S(92 + 12);
    L.sliderCard = (RECT){pad, y, pad + w, y + S(172)};
    for (int i = 0; i < 4; i++)
        L.slider[i] = (RECT){pad + S(86), y + S(16 + i * 40), pad + w - S(52), y + S(16 + i * 40 + 28)};
    y += S(172 + 12);
    L.bottomCard = (RECT){pad, y, pad + w, y + S(148)};
    for (int i = 0; i < PALETTE_N; i++) {
        int cx = pad + S(30 + i * 40);
        L.swatch[i] = (RECT){cx - S(13), y + S(14), cx + S(13), y + S(14 + 26)};
    }
    for (int i = 0; i < 4; i++) {
        int col = i % 2, row = i / 2;
        int x = pad + S(14 + col * 172);
        L.toggle[i] = (RECT){x, y + S(56 + row * 44), x + S(158), y + S(56 + row * 44 + 36)};
    }
    L.monitorPill = (RECT){L.preview.right - S(104), L.preview.bottom - S(36),
                           L.preview.right - S(12), L.preview.bottom - S(12)};
    L.resetBtn = (RECT){cw - pad - S(72), L.bottomCard.bottom + S(10),
                        cw - pad, L.bottomCard.bottom + S(34)};
    return L;
}

static void fill_round(GpGraphics *g, RECT r, float radius, DWORD color) {
    float x = (float)r.left, y = (float)r.top;
    float w = (float)(r.right - r.left), h = (float)(r.bottom - r.top);
    float d = radius * 2;
    GpPath *path = NULL;
    GdipCreatePath(FillModeAlternate, &path);
    GdipAddPathArc(path, x, y, d, d, 180, 90);
    GdipAddPathArc(path, x + w - d, y, d, d, 270, 90);
    GdipAddPathArc(path, x + w - d, y + h - d, d, d, 0, 90);
    GdipAddPathArc(path, x, y + h - d, d, d, 90, 90);
    GdipClosePathFigure(path);
    GpSolidFill *fill = NULL;
    GdipCreateSolidFill(color, &fill);
    GdipFillPath(g, (GpBrush *)fill, path);
    GdipDeleteBrush((GpBrush *)fill);
    GdipDeletePath(path);
}

static void fill_circle(GpGraphics *g, float cx, float cy, float r, DWORD color) {
    GpSolidFill *fill = NULL;
    GdipCreateSolidFill(color, &fill);
    GdipFillEllipse(g, (GpBrush *)fill, cx - r, cy - r, r * 2, r * 2);
    GdipDeleteBrush((GpBrush *)fill);
}

static void stroke_circle(GpGraphics *g, float cx, float cy, float r, float w, DWORD color) {
    GpPen *pen = NULL;
    GdipCreatePen1(color, w, UnitPixel, &pen);
    GdipDrawEllipse(g, pen, cx - r, cy - r, r * 2, r * 2);
    GdipDeletePen(pen);
}

static void draw_text(HDC dc, const wchar_t *text, RECT r, float size, int weight,
                      DWORD color, UINT align) {
    HFONT font = CreateFontW(-S(size), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB((color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF));
    DrawTextW(dc, text, -1, &r, align | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    SelectObject(dc, old);
    DeleteObject(font);
}

static const wchar_t *sliderLabels[] = {L"大小", L"线宽", L"间隙", L"透明度"};
static const int sliderMin[] = {8, 1, 0, 10};
static const int sliderMax[] = {80, 8, 30, 100};
static int slider_get(int i) {
    switch (i) {
    case 0: return cfg.size; case 1: return cfg.thickness;
    case 2: return cfg.gap; default: return cfg.opacity;
    }
}
static void slider_set(int i, int v) {
    v = clampi(v, sliderMin[i], sliderMax[i]);
    switch (i) {
    case 0: cfg.size = v; break; case 1: cfg.thickness = v; break;
    case 2: cfg.gap = v; break; default: cfg.opacity = v; break;
    }
}
static const wchar_t *toggleLabels[] = {L"中心点", L"描边", L"开镜隐藏", L"开机自启"};
static int g_autostart = 0;
static int toggle_get(int i) {
    switch (i) {
    case 0: return cfg.centerDot; case 1: return cfg.outline;
    case 2: return cfg.hideOnAds; default: return g_autostart;
    }
}

static void settings_paint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT client; GetClientRect(hwnd, &client);
    int cw = client.right, ch = client.bottom;
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, cw, ch);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);
    GpGraphics *g = NULL;
    GdipCreateFromHDC(mem, &g);
    GdipSetSmoothingMode(g, SmoothingModeAntiAlias);

    /* 背景 */
    GpSolidFill *bg = NULL;
    GdipCreateSolidFill(COL_BG, &bg);
    GdipFillRectangle(g, (GpBrush *)bg, 0, 0, (float)cw, (float)ch);
    GdipDeleteBrush((GpBrush *)bg);

    Layout L = layout_calc(cw);
    int pad = S(24);

    /* 头部：图标标记 + 名称 */
    RECT mark = {pad, S(20), pad + S(46), S(20 + 46)};
    fill_round(g, mark, S(13), 0xFF101012);
    float mcx = (mark.left + mark.right) / 2.0f, mcy = (mark.top + mark.bottom) / 2.0f;
    stroke_circle(g, mcx, mcy, S(11), S(2.2f), 0xFFFFFFFF);
    GpPen *tick = NULL;
    GdipCreatePen1(0xFFFFFFFF, S(2.2f), UnitPixel, &tick);
    GdipSetPenStartCap(tick, LineCapRound); GdipSetPenEndCap(tick, LineCapRound);
    GdipDrawLine(g, tick, mcx, mcy - S(17), mcx, mcy - S(13));
    GdipDrawLine(g, tick, mcx, mcy + S(13), mcx, mcy + S(17));
    GdipDrawLine(g, tick, mcx - S(17), mcy, mcx - S(13), mcy);
    GdipDrawLine(g, tick, mcx + S(13), mcy, mcx + S(17), mcy);
    GdipDeletePen(tick);
    fill_circle(g, mcx, mcy, S(2.6f), 0xFFFFFFFF);
    draw_text(mem, L"准星工具", (RECT){pad + S(60), S(16), pad + S(220), S(50)}, 23, FW_SEMIBOLD, COL_TEXT, DT_LEFT);
    draw_text(mem, L"极简屏幕叠加", (RECT){pad + S(60), S(48), pad + S(240), S(70)}, 12, FW_NORMAL, COL_SUB, DT_LEFT);
    draw_text(mem, L"v1.0", (RECT){cw - pad - S(60), S(24), cw - pad, S(48)}, 12, FW_NORMAL, COL_SUB, DT_RIGHT);

    /* 预览卡 */
    fill_round(g, L.preview, S(18), COL_PREVIEW);
    float pcx = (L.preview.left + L.preview.right) / 2.0f;
    float pcy = (L.preview.top + L.preview.bottom) / 2.0f;
    float pr = cfg.size > 44 ? 44.0f : (float)cfg.size;
    draw_crosshair(g, pcx, pcy, S(pr), S((float)cfg.thickness),
                   argb_alpha(palette[cfg.color], cfg.opacity),
                   cfg.style, S((float)cfg.gap), cfg.centerDot, cfg.outline);
    fill_round(g, L.monitorPill, S(12), 0x33FFFFFF);
    wchar_t monText[32];
    swprintf(monText, 32, L"显示器 %d/%d", cfg.monitor + 1, g_monitorCount);
    draw_text(mem, monText, L.monitorPill, 11.5f, FW_NORMAL, 0xFFFFFFFF, DT_CENTER);

    /* 样式卡 */
    fill_round(g, L.styleCard, S(18), COL_CARD);
    draw_text(mem, L"样式", (RECT){pad + S(16), L.styleCard.top + S(6), pad + S(80), L.styleCard.top + S(30)},
              13, FW_SEMIBOLD, COL_TEXT, DT_LEFT);
    fill_round(g, L.seg, S(11), COL_SEG_BG);
    int segW = (L.seg.right - L.seg.left) / STYLE_N;
    for (int i = 0; i < STYLE_N; i++) {
        RECT cell = {L.seg.left + i * segW, L.seg.top, L.seg.left + (i + 1) * segW, L.seg.bottom};
        if (i == cfg.style) {
            RECT pill = {cell.left + S(3), cell.top + S(3), cell.right - S(3), cell.bottom - S(3)};
            fill_round(g, pill, S(9), COL_CARD);
        }
        float gx = (cell.left + cell.right) / 2.0f;
        draw_crosshair(g, gx, cell.top + S(17), S(11), S(1.8f), COL_TEXT, i, S(3.5f), 1, 0);
        draw_text(mem, styleNames[i], (RECT){cell.left, cell.bottom - S(19), cell.right, cell.bottom - S(2)},
                  11, i == cfg.style ? FW_SEMIBOLD : FW_NORMAL,
                  i == cfg.style ? COL_TEXT : COL_SUB, DT_CENTER);
    }

    /* 滑杆卡 */
    fill_round(g, L.sliderCard, S(18), COL_CARD);
    for (int i = 0; i < 4; i++) {
        int rowY = L.sliderCard.top + S(16 + i * 40);
        draw_text(mem, sliderLabels[i], (RECT){pad + S(16), rowY, pad + S(80), rowY + S(28)},
                  13, FW_NORMAL, COL_TEXT, DT_LEFT);
        RECT tr = L.slider[i];
        float ty = (tr.top + tr.bottom) / 2.0f;
        float frac = (float)(slider_get(i) - sliderMin[i]) / (float)(sliderMax[i] - sliderMin[i]);
        float knobX = tr.left + frac * (tr.right - tr.left);
        RECT track = {tr.left, (int)(ty - S(2)), tr.right, (int)(ty + S(2))};
        fill_round(g, track, S(2), COL_TRACK);
        RECT filled = {tr.left, track.top, (int)knobX, track.bottom};
        if (filled.right > filled.left) fill_round(g, filled, S(2), COL_ACCENT);
        fill_circle(g, knobX, ty, S(10), 0xFFFFFFFF);
        stroke_circle(g, knobX, ty, S(10), 1.0f, 0x14000000);
        wchar_t val[16];
        if (i == 3) swprintf(val, 16, L"%d%%", slider_get(i));
        else swprintf(val, 16, L"%d", slider_get(i));
        draw_text(mem, val, (RECT){tr.right + S(8), rowY, cw - pad - S(8), rowY + S(28)},
                  13, FW_NORMAL, COL_SUB, DT_RIGHT);
        if (i < 3) {
            RECT sep = {pad + S(16), rowY + S(36), cw - pad - S(16), rowY + S(37)};
            fill_round(g, sep, 0, COL_SEP);
        }
    }

    /* 颜色 + 开关卡 */
    fill_round(g, L.bottomCard, S(18), COL_CARD);
    for (int i = 0; i < PALETTE_N; i++) {
        float cx = (L.swatch[i].left + L.swatch[i].right) / 2.0f;
        float cy = (L.swatch[i].top + L.swatch[i].bottom) / 2.0f;
        if (i == cfg.color) stroke_circle(g, cx, cy, S(15.5f), S(2), COL_ACCENT);
        fill_circle(g, cx, cy, S(12), palette[i]);
        if (i == 0) stroke_circle(g, cx, cy, S(12), 1.0f, COL_SEP);
    }
    for (int i = 0; i < 4; i++) {
        RECT r = L.toggle[i];
        draw_text(mem, toggleLabels[i], (RECT){r.left, r.top, r.right - S(56), r.bottom},
                  13, FW_NORMAL, COL_TEXT, DT_LEFT);
        RECT sw = {r.right - S(48), r.top + S(4), r.right - S(2), r.top + S(4 + 28)};
        fill_round(g, sw, S(14), toggle_get(i) ? COL_GREEN : COL_TRACK);
        float kx = toggle_get(i) ? sw.right - S(15) : sw.left + S(15);
        fill_circle(g, kx, (sw.top + sw.bottom) / 2.0f, S(12), 0xFFFFFFFF);
    }

    /* 页脚 */
    draw_text(mem, L"Ctrl+Alt+Shift+X 设置 · H 隐藏 · C 回中",
              (RECT){pad, L.bottomCard.bottom + S(10), cw - pad - S(80), L.bottomCard.bottom + S(34)},
              11, FW_NORMAL, COL_SUB, DT_LEFT);
    draw_text(mem, L"恢复默认", L.resetBtn, 12, FW_NORMAL, COL_ACCENT, DT_RIGHT);

    GdipDeleteGraphics(g);
    BitBlt(dc, 0, 0, cw, ch, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

/* ---------------- 开机自启 ---------------- */
static void autostart_refresh(void) {
    HKEY key;
    g_autostart = 0;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                      0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS) {
        g_autostart = RegQueryValueExW(key, L"ZhunCrosshair", NULL, NULL, NULL, NULL) == ERROR_SUCCESS;
        RegCloseKey(key);
    }
}
static void autostart_set(int on) {
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                      0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) return;
    if (on) {
        wchar_t path[MAX_PATH + 4];
        GetModuleFileNameW(NULL, path + 1, MAX_PATH);
        path[0] = L'"';
        wcscat(path, L"\"");
        RegSetValueExW(key, L"ZhunCrosshair", 0, REG_SZ,
                       (const BYTE *)path, (DWORD)((wcslen(path) + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(key, L"ZhunCrosshair");
    }
    RegCloseKey(key);
    autostart_refresh();
}

/* ---------------- 交互 ---------------- */
static void apply_change(void) {
    overlay_update();
    if (g_settings) InvalidateRect(g_settings, NULL, FALSE);
}
static int g_dragSlider = -1;

static void slider_from_x(int i, int x, Layout *L) {
    RECT tr = L->slider[i];
    float frac = (float)(x - tr.left) / (float)(tr.right - tr.left);
    if (frac < 0) frac = 0; if (frac > 1) frac = 1;
    slider_set(i, sliderMin[i] + (int)(frac * (sliderMax[i] - sliderMin[i]) + 0.5f));
    apply_change();
}

static int pt_in(RECT r, int x, int y) { return x >= r.left && x < r.right && y >= r.top && y < r.bottom; }

static void settings_click(HWND hwnd, int x, int y) {
    RECT client; GetClientRect(hwnd, &client);
    Layout L = layout_calc(client.right);

    if (pt_in(L.monitorPill, x, y)) {
        monitors_refresh();
        cfg.monitor = (cfg.monitor + 1) % g_monitorCount;
        cfg.dx = cfg.dy = 0;
        config_save(); apply_change(); return;
    }
    if (pt_in(L.seg, x, y)) {
        int segW = (L.seg.right - L.seg.left) / STYLE_N;
        cfg.style = clampi((x - L.seg.left) / segW, 0, STYLE_N - 1);
        config_save(); apply_change(); return;
    }
    for (int i = 0; i < 4; i++) {
        RECT hit = L.slider[i];
        hit.left -= S(12); hit.right += S(12); hit.top -= S(6); hit.bottom += S(6);
        if (pt_in(hit, x, y)) {
            g_dragSlider = i;
            SetCapture(hwnd);
            slider_from_x(i, x, &L);
            return;
        }
    }
    for (int i = 0; i < PALETTE_N; i++) {
        RECT hit = L.swatch[i];
        hit.left -= S(6); hit.right += S(6); hit.top -= S(6); hit.bottom += S(6);
        if (pt_in(hit, x, y)) {
            cfg.color = i;
            config_save(); apply_change(); return;
        }
    }
    for (int i = 0; i < 4; i++) {
        if (pt_in(L.toggle[i], x, y)) {
            switch (i) {
            case 0: cfg.centerDot = !cfg.centerDot; break;
            case 1: cfg.outline = !cfg.outline; break;
            case 2: cfg.hideOnAds = !cfg.hideOnAds; break;
            default: autostart_set(!g_autostart); break;
            }
            config_save(); apply_change(); return;
        }
    }
    if (pt_in(L.resetBtn, x, y)) {
        int mon = cfg.monitor;
        cfg = (Config){0, 26, 2, 6, 100, 2, 1, 1, 0, mon, 0, 0};
        config_save(); apply_change(); return;
    }
}

/* ---------------- 托盘 ---------------- */
#define MENU_SETTINGS 101
#define MENU_TOGGLE 102
#define MENU_CENTER 103
#define MENU_EXIT 104

static void tray_add(HWND hwnd) {
    NOTIFYICONDATAW nid = {0};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = TRAY_ID;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_TRAY;
    nid.hIcon = LoadIconW(g_inst, MAKEINTRESOURCEW(1));
    if (!nid.hIcon) nid.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wcscpy(nid.szTip, L"准星工具");
    Shell_NotifyIconW(NIM_ADD, &nid);
}
static void tray_remove(HWND hwnd) {
    NOTIFYICONDATAW nid = {0};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = TRAY_ID;
    Shell_NotifyIconW(NIM_DELETE, &nid);
}
static void show_settings(void) {
    ShowWindow(g_settings, SW_SHOW);
    SetForegroundWindow(g_settings);
}
static void tray_menu(HWND hwnd) {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, MENU_SETTINGS, L"打开设置");
    AppendMenuW(menu, MF_STRING, MENU_TOGGLE, g_visible ? L"隐藏准星" : L"显示准星");
    AppendMenuW(menu, MF_STRING, MENU_CENTER, L"回到中心");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, MENU_EXIT, L"退出");
    POINT pt; GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
    DestroyMenu(menu);
}

/* ---------------- 窗口过程 ---------------- */
static LRESULT CALLBACK settings_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: settings_paint(hwnd); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_LBUTTONDOWN: settings_click(hwnd, (short)LOWORD(lp), (short)HIWORD(lp)); return 0;
    case WM_MOUSEMOVE:
        if (g_dragSlider >= 0) {
            RECT client; GetClientRect(hwnd, &client);
            Layout L = layout_calc(client.right);
            slider_from_x(g_dragSlider, (short)LOWORD(lp), &L);
        }
        return 0;
    case WM_LBUTTONUP:
        if (g_dragSlider >= 0) { g_dragSlider = -1; ReleaseCapture(); config_save(); }
        return 0;
    case WM_CLOSE: ShowWindow(hwnd, SW_HIDE); return 0;
    case WM_DPICHANGED: {
        g_scale = HIWORD(wp) / 96.0f;
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK overlay_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_HOTKEY:
        switch (wp) {
        case HK_SETTINGS:
            if (IsWindowVisible(g_settings)) ShowWindow(g_settings, SW_HIDE);
            else show_settings();
            break;
        case HK_HIDE: g_visible = !g_visible; overlay_update(); break;
        case HK_CENTER: cfg.dx = cfg.dy = 0; config_save(); overlay_update(); break;
        case HK_MONITOR:
            monitors_refresh();
            cfg.monitor = (cfg.monitor + 1) % g_monitorCount;
            cfg.dx = cfg.dy = 0; config_save(); apply_change();
            break;
        case HK_LEFT: cfg.dx--; config_save(); overlay_update(); break;
        case HK_RIGHT: cfg.dx++; config_save(); overlay_update(); break;
        case HK_UP: cfg.dy--; config_save(); overlay_update(); break;
        case HK_DOWN: cfg.dy++; config_save(); overlay_update(); break;
        }
        return 0;
    case WM_TIMER:
        if (wp == TIMER_ADS) {
            int ads = cfg.hideOnAds && (GetAsyncKeyState(VK_RBUTTON) & 0x8000);
            if (ads != g_adsHidden) { g_adsHidden = ads; overlay_update(); }
        }
        return 0;
    case WM_DISPLAYCHANGE: overlay_update(); return 0;
    case WM_TRAY:
        if (LOWORD(lp) == WM_LBUTTONDBLCLK) show_settings();
        else if (LOWORD(lp) == WM_RBUTTONUP) tray_menu(hwnd);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case MENU_SETTINGS: show_settings(); break;
        case MENU_TOGGLE: g_visible = !g_visible; overlay_update(); break;
        case MENU_CENTER: cfg.dx = cfg.dy = 0; config_save(); overlay_update(); break;
        case MENU_EXIT: DestroyWindow(hwnd); break;
        }
        return 0;
    case WM_DESTROY:
        tray_remove(hwnd);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ---------------- 入口 ---------------- */
int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    g_inst = inst;

    HANDLE mutex = CreateMutexW(NULL, FALSE, L"ZhunCrosshairSingleInstance");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(L"ZhunSettings", NULL);
        if (existing) { ShowWindow(existing, SW_SHOW); SetForegroundWindow(existing); }
        return 0;
    }

    typedef BOOL (WINAPI *DpiCtxFn)(HANDLE);
    DpiCtxFn setDpiCtx = (DpiCtxFn)GetProcAddress(GetModuleHandleW(L"user32.dll"),
                                                  "SetProcessDpiAwarenessContext");
    if (setDpiCtx) setDpiCtx((HANDLE)-4); /* PER_MONITOR_AWARE_V2 */

    GdiplusStartupInput gsi = {0};
    gsi.GdiplusVersion = 1;
    GdiplusStartup(&g_gdiplus, &gsi, NULL);

    config_path();
    int firstRun = GetFileAttributesW(g_iniPath) == INVALID_FILE_ATTRIBUTES;
    config_load();
    monitors_refresh();
    autostart_refresh();
    g_scale = GetDpiForSystem() / 96.0f;
    if (g_scale < 0.75f) g_scale = 1.0f;

    WNDCLASSW wc = {0};
    wc.lpfnWndProc = overlay_proc;
    wc.hInstance = inst;
    wc.lpszClassName = L"ZhunOverlay";
    RegisterClassW(&wc);

    wc.lpfnWndProc = settings_proc;
    wc.lpszClassName = L"ZhunSettings";
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    RegisterClassW(&wc);

    g_overlay = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        L"ZhunOverlay", L"准星工具", WS_POPUP, 0, 0, 10, 10, NULL, NULL, inst, NULL);

    RECT wr = {0, 0, S(400), S(702)};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRectEx(&wr, style, FALSE, 0);
    g_settings = CreateWindowExW(
        0, L"ZhunSettings", L"准星工具 — 设置", style,
        CW_USEDEFAULT, CW_USEDEFAULT, wr.right - wr.left, wr.bottom - wr.top,
        NULL, NULL, inst, NULL);

    UINT mod = MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_NOREPEAT;
    RegisterHotKey(g_overlay, HK_SETTINGS, mod, 'X');
    RegisterHotKey(g_overlay, HK_HIDE, mod, 'H');
    RegisterHotKey(g_overlay, HK_CENTER, mod, 'C');
    RegisterHotKey(g_overlay, HK_MONITOR, mod, 'M');
    RegisterHotKey(g_overlay, HK_LEFT, mod, VK_LEFT);
    RegisterHotKey(g_overlay, HK_RIGHT, mod, VK_RIGHT);
    RegisterHotKey(g_overlay, HK_UP, mod, VK_UP);
    RegisterHotKey(g_overlay, HK_DOWN, mod, VK_DOWN);
    SetTimer(g_overlay, TIMER_ADS, 40, NULL);

    tray_add(g_overlay);
    overlay_update();
    if (firstRun) show_settings();

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    GdiplusShutdown(g_gdiplus);
    if (mutex) CloseHandle(mutex);
    return 0;
}
