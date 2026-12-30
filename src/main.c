/*
 * 准星工具 — 十字准星叠加与实时帧率 HUD
 * 纯 C17 + Win32 / GDI+ / ETW 原生实现。无联网、无遥测、无注入。
 * 透明置顶、鼠标穿透的叠加窗口 + 中文极简多标签设置界面。
 */
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <shellapi.h>
#include <commdlg.h>
#include <objidl.h>
#include <gdiplus.h>
#include <wmistr.h>
#include <evntrace.h>
#include <evntcons.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define APP_VERSION     L"v1.1.0"
#define APP_MUTEX_NAME  L"ZhunCrosshairSingleInstance"
#define FPS_ETW_SESSION L"ZhunCrosshairFpsSession"

/* ---------------- 常量 ---------------- */
#define PALETTE_N 8
#define STYLE_N   8
#define CORNER_N  5   /* 左上 右上 左下 右下 自由 */
#define PRESET_N  4
#define HK_COUNT  9
#define TAB_COUNT 4
#define FPS_RING_SIZE 512
#define GRAPH_SAMPLES 48
#define SC_SLOTS  4
#define MAX_MONITORS 16

/* 窗口/菜单/热键 ID */
#define WM_TRAY       (WM_APP + 1)
#define WM_EDIT_DONE  (WM_APP + 2)
#define TRAY_ID       1
#define TIMER_ADS     1
#define TIMER_FPS     2
#define TIMER_BLOOM   3
#define ADS_MS        40
#define FPS_MS        500
#define BLOOM_MS      28

enum {
    HK_SETTINGS = 1,
    HK_HIDE,
    HK_FPS,
    HK_CENTER,
    HK_MONITOR,
    HK_LEFT,
    HK_RIGHT,
    HK_UP,
    HK_DOWN
};

enum {
    MENU_SETTINGS = 101,
    MENU_TOGGLE,
    MENU_FPS,
    MENU_FPS_UNLOCK,
    MENU_ELEVATE,
    MENU_MONITOR,
    MENU_CENTER,
    MENU_EXIT,
    MENU_STYLE_BASE  = 200,
    MENU_COLOR_BASE  = 220,
    MENU_PRESET_BASE = 240
};

/* Apple 系统色板（准星颜色） */
static const DWORD palette[PALETTE_N] = {
    0xFFFFFFFF, /* 白 */
    0xFF1D1D1F, /* 黑 */
    0xFF30D158, /* 绿 */
    0xFF64D2FF, /* 青 */
    0xFFFFD60A, /* 黄 */
    0xFFFF453A, /* 红 */
    0xFFFF9F0A, /* 橙 */
    0xFFBF5AF2, /* 紫 */
};
static const wchar_t *colorNames[PALETTE_N] = {
    L"纯白", L"曜黑", L"翡翠绿", L"天空青", L"明黄", L"珊瑚红", L"活力橙", L"紫罗兰"
};
static const wchar_t *styleNames[STYLE_N] = {
    L"十字", L"圆环", L"取景", L"四点", L"菱形", L"T 型", L"圆点", L"狙击"
};
static const wchar_t *cornerNames[CORNER_N] = {
    L"左上", L"右上", L"左下", L"右下", L"自由"
};
static const wchar_t *tabNames[TAB_COUNT] = {
    L"准星", L"帧率", L"预设", L"热键"
};
static const wchar_t *themeNames[3] = {
    L"跟随系统", L"浅色", L"深色"
};
static const wchar_t *hkActionNames[HK_COUNT] = {
    L"显示 / 隐藏设置",
    L"显示 / 隐藏准星",
    L"显示 / 隐藏帧率",
    L"准星回到中心",
    L"切换显示器",
    L"准星向左微调",
    L"准星向右微调",
    L"准星向上微调",
    L"准星向下微调"
};
static const int nudgeChoices[3] = {1, 5, 10};

/* ---------------- 主题配色（浅色 / 深色） ---------------- */
typedef struct {
    DWORD bg, card, text, sub, sep, accent, green, amber, red, track, segBg, preview, pillBg;
    DWORD cardBorder;
    int dark;
} Theme;

static const Theme THEME_LIGHT = {
    0xFFF5F5F7, 0xFFFFFFFF, 0xFF1D1D1F, 0xFF86868B, 0xFFE8E8ED,
    0xFF0071E3, 0xFF34C759, 0xFFFF9F0A, 0xFFFF453A, 0xFFE3E3E8,
    0xFFE9E9EE, 0xFF101012, 0xFFF0F0F5, 0x10000000, 0
};
static const Theme THEME_DARK = {
    0xFF1C1C1E, 0xFF2C2C2E, 0xFFF5F5F7, 0xFF98989D, 0xFF3A3A3C,
    0xFF0A84FF, 0xFF30D158, 0xFFFF9F0A, 0xFFFF453A, 0xFF48484A,
    0xFF3A3A3C, 0xFF0D0D0F, 0xFF3A3A3C, 0x1FFFFFFF, 1
};
static const Theme *T = &THEME_LIGHT;

/* ---------------- 配置数据结构 ---------------- */
typedef struct {
    wchar_t name[32];
    wchar_t exe[64];       /* 绑定进程名（如 cs2.exe），留空表示不自动切换 */
    int style;             /* 0..7 */
    int size;              /* 8..80 */
    int thickness;         /* 1..8 */
    int gap;               /* 0..30 */
    int opacity;           /* 10..100 */
    int color;             /* 0..7 */
    int centerDot;
    int outline;
    int hideOnAds;
    int fireBloom;
    int dx, dy;
    int useCustomPng;
    wchar_t pngPath[MAX_PATH];
} Preset;

typedef struct {
    UINT mod;              /* MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_WIN */
    UINT vk;               /* 0 表示未绑定 */
} HotkeyBind;

typedef struct {
    /* 当前活动准星参数（与 presets[activePreset] 同步） */
    int activePreset;
    int autoPreset;
    int keepTopmost;
    int monitor;
    int theme;             /* 0跟随系统 1浅色 2深色 */
    int nudgeStep;         /* 1 / 5 / 10 */
    /* FPS HUD */
    int showFps;
    int fpsCorner;         /* 0左上 1右上 2左下 3右下 4自由 */
    int fpsX, fpsY;        /* 自由模式下相对当前显示器左上角偏移 */
    int fpsShowMs;
    int fpsShowLow1;
    int fpsShowGraph;
    int fpsOpacity;        /* 30..100 */
    int fpsScale;          /* 80..150 */
    Preset presets[PRESET_N];
    HotkeyBind hotkeys[HK_COUNT];
} AppConfig;

static const HotkeyBind DEFAULT_HOTKEYS[HK_COUNT] = {
    {MOD_CONTROL | MOD_ALT | MOD_SHIFT, 'X'},
    {MOD_CONTROL | MOD_ALT | MOD_SHIFT, 'H'},
    {MOD_CONTROL | MOD_ALT | MOD_SHIFT, 'F'},
    {MOD_CONTROL | MOD_ALT | MOD_SHIFT, 'C'},
    {MOD_CONTROL | MOD_ALT | MOD_SHIFT, 'M'},
    {MOD_CONTROL | MOD_ALT | MOD_SHIFT, VK_LEFT},
    {MOD_CONTROL | MOD_ALT | MOD_SHIFT, VK_RIGHT},
    {MOD_CONTROL | MOD_ALT | MOD_SHIFT, VK_UP},
    {MOD_CONTROL | MOD_ALT | MOD_SHIFT, VK_DOWN},
};

static AppConfig g_cfg;
static int g_hkOk[HK_COUNT];

static Preset *cur_preset(void) {
    int idx = g_cfg.activePreset;
    if (idx < 0 || idx >= PRESET_N) idx = 0;
    return &g_cfg.presets[idx];
}

/* ---------------- 全局状态 ---------------- */
static HINSTANCE g_inst;
static HWND g_overlay, g_fpsOverlay, g_settings, g_editDlg;
static ULONG_PTR g_gdiplus;
static UINT g_msgTaskbarCreated = 0;
static HWINEVENTHOOK g_fgHook = NULL;

static int g_visible = 1;
static int g_adsHidden = 0;
static int g_autostart = 0;
static int g_saveFailed = 0;
static int g_activeTab = 0;
static int g_fpsUnlocked = 0;
static int g_dragSlider = -1;       /* 0..3 准星滑杆，10..11 FPS滑杆 */
static int g_recHotkey = -1;        /* 正在录制的热键下标 0..HK_COUNT-1 */
static int g_editPresetIdx = -1;

static float g_bloomOffset = 0.0f;  /* 动态开火扩散量 px */
static DWORD g_lastNudgeTick = 0;
static int g_lastNudgeDir = 0;

static wchar_t g_iniPath[MAX_PATH];
static wchar_t g_lastFgExe[64];
static RECT g_monitors[MAX_MONITORS];
static int g_monitorCount = 1;
static float g_scale = 1.0f;

/* 自定义 PNG 缓存 */
static GpImage *g_pngImg = NULL;
static wchar_t g_pngLoadedPath[MAX_PATH];
static int g_pngFailed = 0;

/* ---------------- 基础工具 ---------------- */
static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float Sf(float v) { return v * g_scale; }
static int S(float v) { return (int)(v * g_scale + 0.5f); }
static int pt_in(RECT r, int x, int y) { return x >= r.left && x < r.right && y >= r.top && y < r.bottom; }

static void copy_wstr(wchar_t *dst, size_t dstCount, const wchar_t *src) {
    if (!dst || dstCount == 0) return;
    if (!src) { dst[0] = L'\0'; return; }
    size_t n = wcslen(src);
    if (n >= dstCount) n = dstCount - 1;
    memcpy(dst, src, n * sizeof(wchar_t));
    dst[n] = L'\0';
}

static const wchar_t *base_name(const wchar_t *path) {
    if (!path) return L"";
    const wchar_t *s1 = wcsrchr(path, L'\\');
    const wchar_t *s2 = wcsrchr(path, L'/');
    const wchar_t *p = s1 > s2 ? s1 : s2;
    return p ? p + 1 : path;
}

static int is_system_dark(void) {
    DWORD val = 1, sz = sizeof(val);
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS) {
        RegQueryValueExW(key, L"AppsUseLightTheme", NULL, NULL, (LPBYTE)&val, &sz);
        RegCloseKey(key);
    }
    return val == 0;
}

static void apply_dwm_dark_titlebar(HWND hwnd, int dark) {
    if (!hwnd) return;
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return;
    FARPROC raw = GetProcAddress(dwm, "DwmSetWindowAttribute");
    if (raw) {
        HRESULT (WINAPI *setAttr)(HWND, DWORD, LPCVOID, DWORD) = NULL;
        memcpy(&setAttr, &raw, sizeof(setAttr));
        BOOL b = dark ? TRUE : FALSE;
        /* 20 = Win10 2004+ / Win11, 19 = older Win10 */
        if (FAILED(setAttr(hwnd, 20, &b, sizeof(b)))) {
            setAttr(hwnd, 19, &b, sizeof(b));
        }
    }
    FreeLibrary(dwm);
}

static void theme_refresh(void) {
    int dark = (g_cfg.theme == 2) || (g_cfg.theme == 0 && is_system_dark());
    T = dark ? &THEME_DARK : &THEME_LIGHT;
    if (g_settings) apply_dwm_dark_titlebar(g_settings, dark);
    if (g_editDlg) apply_dwm_dark_titlebar(g_editDlg, dark);
}

/* ---------------- 默认预设初始化 ---------------- */
static void preset_defaults(Preset *p, const wchar_t *name, int style, int size,
                            int thick, int gap, int color, int dot, int outline) {
    memset(p, 0, sizeof(*p));
    copy_wstr(p->name, 32, name);
    p->style = style;
    p->size = size;
    p->thickness = thick;
    p->gap = gap;
    p->opacity = 100;
    p->color = color;
    p->centerDot = dot;
    p->outline = outline;
}

static void config_init_defaults(void) {
    memset(&g_cfg, 0, sizeof(g_cfg));
    g_cfg.activePreset = 0;
    g_cfg.autoPreset = 0;
    g_cfg.keepTopmost = 1;
    g_cfg.monitor = 0;
    g_cfg.theme = 0;
    g_cfg.nudgeStep = 1;
    g_cfg.showFps = 0;
    g_cfg.fpsCorner = 0;
    g_cfg.fpsX = 16;
    g_cfg.fpsY = 16;
    g_cfg.fpsShowMs = 1;
    g_cfg.fpsShowLow1 = 0;
    g_cfg.fpsShowGraph = 0;
    g_cfg.fpsOpacity = 82;
    g_cfg.fpsScale = 100;
    preset_defaults(&g_cfg.presets[0], L"默认", 0, 26, 2, 6, 2, 1, 1);
    preset_defaults(&g_cfg.presets[1], L"步枪", 5, 18, 2, 4, 3, 0, 1);
    preset_defaults(&g_cfg.presets[2], L"狙击", 7, 34, 2, 4, 5, 1, 1);
    preset_defaults(&g_cfg.presets[3], L"极简", 6, 12, 2, 0, 4, 1, 1);
    for (int i = 0; i < HK_COUNT; i++) g_cfg.hotkeys[i] = DEFAULT_HOTKEYS[i];
}

/* ---------------- 配置读写 ---------------- */
static int config_path(void) {
    DWORD n = GetModuleFileNameW(NULL, g_iniPath, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) { g_iniPath[0] = L'\0'; return 0; }
    wchar_t *slash = wcsrchr(g_iniPath, L'\\');
    if (!slash) { g_iniPath[0] = L'\0'; return 0; }
    size_t prefixLen = (size_t)(slash - g_iniPath + 1);
    const wchar_t *fname = L"zhun.ini";
    size_t fnameLen = wcslen(fname);
    if (prefixLen + fnameLen + 1 > MAX_PATH) { g_iniPath[0] = L'\0'; return 0; }
    memcpy(slash + 1, fname, (fnameLen + 1) * sizeof(wchar_t));
    return 1;
}

static int ini_int(const wchar_t *sec, const wchar_t *key, int defVal) {
    if (!g_iniPath[0]) return defVal;
    return (int)GetPrivateProfileIntW(sec, key, (UINT)defVal, g_iniPath);
}

static void ini_str(const wchar_t *sec, const wchar_t *key, const wchar_t *defVal,
                    wchar_t *out, DWORD outCount) {
    if (!g_iniPath[0]) { copy_wstr(out, outCount, defVal); return; }
    GetPrivateProfileStringW(sec, key, defVal ? defVal : L"", out, outCount, g_iniPath);
}

static int ini_write_int(const wchar_t *sec, const wchar_t *key, int val) {
    wchar_t buf[32];
    swprintf(buf, 32, L"%d", val);
    return WritePrivateProfileStringW(sec, key, buf, g_iniPath) != 0;
}

static void load_preset_from_section(Preset *p, const wchar_t *sec) {
    ini_str(sec, L"name", p->name, p->name, 32);
    if (!p->name[0]) copy_wstr(p->name, 32, L"预设");
    ini_str(sec, L"exe", p->exe, p->exe, 64);
    p->style        = clampi(ini_int(sec, L"style", p->style), 0, STYLE_N - 1);
    p->size         = clampi(ini_int(sec, L"size", p->size), 8, 80);
    p->thickness    = clampi(ini_int(sec, L"thickness", p->thickness), 1, 8);
    p->gap          = clampi(ini_int(sec, L"gap", p->gap), 0, 30);
    p->opacity      = clampi(ini_int(sec, L"opacity", p->opacity), 10, 100);
    p->color        = clampi(ini_int(sec, L"color", p->color), 0, PALETTE_N - 1);
    p->centerDot    = ini_int(sec, L"centerDot", p->centerDot) != 0;
    p->outline      = ini_int(sec, L"outline", p->outline) != 0;
    p->hideOnAds    = ini_int(sec, L"hideOnAds", p->hideOnAds) != 0;
    p->fireBloom    = ini_int(sec, L"fireBloom", p->fireBloom) != 0;
    p->dx           = clampi(ini_int(sec, L"dx", p->dx), -4000, 4000);
    p->dy           = clampi(ini_int(sec, L"dy", p->dy), -4000, 4000);
    p->useCustomPng = ini_int(sec, L"useCustomPng", p->useCustomPng) != 0;
    ini_str(sec, L"pngPath", p->pngPath, p->pngPath, MAX_PATH);
}

static int save_preset_to_section(const Preset *p, const wchar_t *sec) {
    int ok = 1;
    ok &= WritePrivateProfileStringW(sec, L"name", p->name, g_iniPath) != 0;
    ok &= WritePrivateProfileStringW(sec, L"exe", p->exe, g_iniPath) != 0;
    ok &= ini_write_int(sec, L"style", p->style);
    ok &= ini_write_int(sec, L"size", p->size);
    ok &= ini_write_int(sec, L"thickness", p->thickness);
    ok &= ini_write_int(sec, L"gap", p->gap);
    ok &= ini_write_int(sec, L"opacity", p->opacity);
    ok &= ini_write_int(sec, L"color", p->color);
    ok &= ini_write_int(sec, L"centerDot", p->centerDot);
    ok &= ini_write_int(sec, L"outline", p->outline);
    ok &= ini_write_int(sec, L"hideOnAds", p->hideOnAds);
    ok &= ini_write_int(sec, L"fireBloom", p->fireBloom);
    ok &= ini_write_int(sec, L"dx", p->dx);
    ok &= ini_write_int(sec, L"dy", p->dy);
    ok &= ini_write_int(sec, L"useCustomPng", p->useCustomPng);
    ok &= WritePrivateProfileStringW(sec, L"pngPath", p->pngPath, g_iniPath) != 0;
    return ok;
}

static void config_load(void) {
    config_init_defaults();
    if (!config_path()) return;

    /* 兼容 v1.0.0 旧版 [zhun] 单配置段：若无 [preset0] 则先读入预设 0 */
    wchar_t probe[16];
    GetPrivateProfileStringW(L"preset0", L"style", L"", probe, 16, g_iniPath);
    if (!probe[0]) {
        load_preset_from_section(&g_cfg.presets[0], L"zhun");
    }
    for (int i = 0; i < PRESET_N; i++) {
        wchar_t sec[16];
        swprintf(sec, 16, L"preset%d", i);
        load_preset_from_section(&g_cfg.presets[i], sec);
    }

    g_cfg.activePreset = clampi(ini_int(L"zhun", L"activePreset", 0), 0, PRESET_N - 1);
    g_cfg.autoPreset   = ini_int(L"zhun", L"autoPreset", 0) != 0;
    g_cfg.keepTopmost  = ini_int(L"zhun", L"keepTopmost", 1) != 0;
    g_cfg.monitor      = ini_int(L"zhun", L"monitor", 0);
    g_cfg.theme        = clampi(ini_int(L"zhun", L"theme", 0), 0, 2);
    int ns             = ini_int(L"zhun", L"nudgeStep", 1);
    g_cfg.nudgeStep    = (ns == 5 || ns == 10) ? ns : 1;
    g_cfg.showFps      = ini_int(L"zhun", L"showFps", 0) != 0;
    g_cfg.fpsCorner    = clampi(ini_int(L"zhun", L"fpsCorner", 0), 0, CORNER_N - 1);
    g_cfg.fpsX         = clampi(ini_int(L"zhun", L"fpsX", 16), -4000, 8000);
    g_cfg.fpsY         = clampi(ini_int(L"zhun", L"fpsY", 16), -4000, 8000);
    g_cfg.fpsShowMs    = ini_int(L"zhun", L"fpsShowMs", 1) != 0;
    g_cfg.fpsShowLow1  = ini_int(L"zhun", L"fpsShowLow1", 0) != 0;
    g_cfg.fpsShowGraph = ini_int(L"zhun", L"fpsShowGraph", 0) != 0;
    g_cfg.fpsOpacity   = clampi(ini_int(L"zhun", L"fpsOpacity", 82), 30, 100);
    g_cfg.fpsScale     = clampi(ini_int(L"zhun", L"fpsScale", 100), 80, 150);

    for (int i = 0; i < HK_COUNT; i++) {
        wchar_t km[16], kv[16];
        swprintf(km, 16, L"mod%d", i);
        swprintf(kv, 16, L"vk%d", i);
        g_cfg.hotkeys[i].mod = (UINT)ini_int(L"hotkeys", km, (int)DEFAULT_HOTKEYS[i].mod);
        g_cfg.hotkeys[i].vk  = (UINT)ini_int(L"hotkeys", kv, (int)DEFAULT_HOTKEYS[i].vk);
    }
}

static void config_save(void) {
    if (!g_iniPath[0]) { g_saveFailed = 1; return; }
    int ok = 1;
    ok &= ini_write_int(L"zhun", L"activePreset", g_cfg.activePreset);
    ok &= ini_write_int(L"zhun", L"autoPreset", g_cfg.autoPreset);
    ok &= ini_write_int(L"zhun", L"keepTopmost", g_cfg.keepTopmost);
    ok &= ini_write_int(L"zhun", L"monitor", g_cfg.monitor);
    ok &= ini_write_int(L"zhun", L"theme", g_cfg.theme);
    ok &= ini_write_int(L"zhun", L"nudgeStep", g_cfg.nudgeStep);
    ok &= ini_write_int(L"zhun", L"showFps", g_cfg.showFps);
    ok &= ini_write_int(L"zhun", L"fpsCorner", g_cfg.fpsCorner);
    ok &= ini_write_int(L"zhun", L"fpsX", g_cfg.fpsX);
    ok &= ini_write_int(L"zhun", L"fpsY", g_cfg.fpsY);
    ok &= ini_write_int(L"zhun", L"fpsShowMs", g_cfg.fpsShowMs);
    ok &= ini_write_int(L"zhun", L"fpsShowLow1", g_cfg.fpsShowLow1);
    ok &= ini_write_int(L"zhun", L"fpsShowGraph", g_cfg.fpsShowGraph);
    ok &= ini_write_int(L"zhun", L"fpsOpacity", g_cfg.fpsOpacity);
    ok &= ini_write_int(L"zhun", L"fpsScale", g_cfg.fpsScale);

    /* 同时镜像当前预设字段到 [zhun]，便于人工查看 */
    for (int i = 0; i < PRESET_N; i++) {
        wchar_t sec[16];
        swprintf(sec, 16, L"preset%d", i);
        ok &= save_preset_to_section(&g_cfg.presets[i], sec);
    }
    for (int i = 0; i < HK_COUNT; i++) {
        wchar_t km[16], kv[16];
        swprintf(km, 16, L"mod%d", i);
        swprintf(kv, 16, L"vk%d", i);
        ok &= ini_write_int(L"hotkeys", km, (int)g_cfg.hotkeys[i].mod);
        ok &= ini_write_int(L"hotkeys", kv, (int)g_cfg.hotkeys[i].vk);
    }
    g_saveFailed = !ok;
}

/* ---------------- 显示器 ---------------- */
static BOOL CALLBACK monitor_cb(HMONITOR mon, HDC dc, LPRECT rc, LPARAM lp) {
    (void)mon; (void)dc; (void)lp;
    if (g_monitorCount < MAX_MONITORS) g_monitors[g_monitorCount++] = *rc;
    return TRUE;
}

static void monitors_refresh(void) {
    g_monitorCount = 0;
    EnumDisplayMonitors(NULL, NULL, monitor_cb, 0);
    if (g_monitorCount == 0) {
        g_monitors[0] = (RECT){0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
        g_monitorCount = 1;
    }
    g_cfg.monitor = clampi(g_cfg.monitor, 0, g_monitorCount - 1);
}

static DWORD get_refresh_hz(void) {
    DEVMODEW dm;
    memset(&dm, 0, sizeof(dm));
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1) {
        return dm.dmDisplayFrequency;
    }
    return 0;
}

/* ---------------- 缓存层 DIBSection（True PARGB） ---------------- */
typedef struct {
    HDC memDC;
    HBITMAP bmp;
    HGDIOBJ oldBmp;
    void *bits;
    int w, h;
} LayeredBuf;

static LayeredBuf g_crossBuf = {0};
static LayeredBuf g_fpsBuf = {0};

static void lbuf_free(LayeredBuf *lb) {
    if (lb->memDC) {
        if (lb->oldBmp) SelectObject(lb->memDC, lb->oldBmp);
        if (lb->bmp) DeleteObject(lb->bmp);
        DeleteDC(lb->memDC);
    }
    memset(lb, 0, sizeof(*lb));
}

static int lbuf_ensure(LayeredBuf *lb, HDC screen, int w, int h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (lb->memDC && lb->bmp && lb->w == w && lb->h == h) return 1;
    lbuf_free(lb);
    lb->memDC = CreateCompatibleDC(screen);
    if (!lb->memDC) return 0;
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    lb->bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &lb->bits, NULL, 0);
    if (!lb->bmp || !lb->bits) { lbuf_free(lb); return 0; }
    lb->oldBmp = SelectObject(lb->memDC, lb->bmp);
    lb->w = w;
    lb->h = h;
    return 1;
}

static int lbuf_begin_gdip(LayeredBuf *lb, GpBitmap **outBmp, GpGraphics **outG) {
    *outBmp = NULL;
    *outG = NULL;
    if (!lb->bits || lb->w <= 0 || lb->h <= 0) return 0;
    if (GdipCreateBitmapFromScan0(lb->w, lb->h, lb->w * 4, PixelFormat32bppPARGB,
                                  (BYTE *)lb->bits, outBmp) != Ok || !*outBmp) {
        return 0;
    }
    if (GdipGetImageGraphicsContext((GpImage *)*outBmp, outG) != Ok || !*outG) {
        GdipDisposeImage((GpImage *)*outBmp);
        *outBmp = NULL;
        return 0;
    }
    GdipGraphicsClear(*outG, 0x00000000);
    GdipSetSmoothingMode(*outG, SmoothingModeAntiAlias);
    GdipSetCompositingMode(*outG, CompositingModeSourceOver);
    return 1;
}

/* ---------------- 字体缓存 ---------------- */
enum {
    FONT_TITLE = 0,
    FONT_HERO,
    FONT_SUB,
    FONT_SMALL,
    FONT_LABEL,
    FONT_LABEL_BOLD,
    FONT_SEG,
    FONT_SEG_BOLD,
    FONT_COUNT
};
static HFONT g_fonts[FONT_COUNT];
static float g_fontScale = -1.0f;

static void fonts_destroy(void) {
    for (int i = 0; i < FONT_COUNT; i++) {
        if (g_fonts[i]) { DeleteObject(g_fonts[i]); g_fonts[i] = NULL; }
    }
    g_fontScale = -1.0f;
}

static HFONT font_get(int id) {
    if (fabsf(g_fontScale - g_scale) > 0.001f) {
        fonts_destroy();
        static const struct { float sz; int w; } specs[FONT_COUNT] = {
            {20.0f, FW_SEMIBOLD}, /* FONT_TITLE */
            {28.0f, FW_BOLD},     /* FONT_HERO */
            {11.5f, FW_NORMAL},   /* FONT_SUB */
            {10.5f, FW_NORMAL},   /* FONT_SMALL */
            {12.5f, FW_NORMAL},   /* FONT_LABEL */
            {12.5f, FW_SEMIBOLD}, /* FONT_LABEL_BOLD */
            {10.5f, FW_NORMAL},   /* FONT_SEG */
            {10.5f, FW_SEMIBOLD}, /* FONT_SEG_BOLD */
        };
        for (int i = 0; i < FONT_COUNT; i++) {
            g_fonts[i] = CreateFontW(-S(specs[i].sz), 0, 0, 0, specs[i].w,
                                     FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                     OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                     CLEARTYPE_QUALITY, DEFAULT_PITCH,
                                     L"Microsoft YaHei UI");
        }
        g_fontScale = g_scale;
    }
    return g_fonts[id];
}

/* ---------------- 自定义 PNG 资源管理 ---------------- */
static void png_cache_free(void) {
    if (g_pngImg) {
        GdipDisposeImage(g_pngImg);
        g_pngImg = NULL;
    }
    g_pngLoadedPath[0] = L'\0';
    g_pngFailed = 0;
}

static GpImage *png_cache_get(const Preset *p) {
    if (!p->useCustomPng || !p->pngPath[0]) {
        png_cache_free();
        return NULL;
    }
    if (wcscmp(g_pngLoadedPath, p->pngPath) == 0) {
        return g_pngImg;
    }
    png_cache_free();
    copy_wstr(g_pngLoadedPath, MAX_PATH, p->pngPath);
    if (GdipLoadImageFromFile(p->pngPath, &g_pngImg) != Ok || !g_pngImg) {
        g_pngImg = NULL;
        g_pngFailed = 1;
    }
    return g_pngImg;
}

static void draw_custom_png(GpGraphics *g, GpImage *img, float cx, float cy, float maxRadius, int opacityPct) {
    if (!img) return;
    UINT iw = 0, ih = 0;
    GdipGetImageWidth(img, &iw);
    GdipGetImageHeight(img, &ih);
    if (iw == 0 || ih == 0) return;
    float side = maxRadius * 2.0f;
    float scale = (iw >= ih) ? (side / (float)iw) : (side / (float)ih);
    float dw = (float)iw * scale;
    float dh = (float)ih * scale;
    GpImageAttributes *attr = NULL;
    if (opacityPct < 100 && GdipCreateImageAttributes(&attr) == Ok && attr) {
        ColorMatrix cm = {{
            {1, 0, 0, 0, 0},
            {0, 1, 0, 0, 0},
            {0, 0, 1, 0, 0},
            {0, 0, 0, (float)clampi(opacityPct, 0, 100) / 100.0f, 0},
            {0, 0, 0, 0, 1}
        }};
        GdipSetImageAttributesColorMatrix(attr, ColorAdjustTypeDefault, TRUE, &cm, NULL, ColorMatrixFlagsDefault);
    }
    GdipSetInterpolationMode(g, InterpolationModeHighQualityBicubic);
    GdipDrawImageRectRect(g, img, cx - dw * 0.5f, cy - dh * 0.5f, dw, dh,
                          0.0f, 0.0f, (float)iw, (float)ih, UnitPixel, attr, NULL, NULL);
    if (attr) GdipDisposeImageAttributes(attr);
}

/* ---------------- GDI+ 绘图辅助 ---------------- */
static DWORD argb_alpha(DWORD c, int opacityPct) {
    DWORD a = (c >> 24) & 0xFF;
    a = (a * (DWORD)clampi(opacityPct, 0, 100)) / 100;
    return (a << 24) | (c & 0x00FFFFFF);
}

static void fill_round_f(GpGraphics *g, float x, float y, float w, float h, float radius, DWORD color) {
    if (w <= 0.0f || h <= 0.0f) return;
    GpSolidFill *fill = NULL;
    if (GdipCreateSolidFill(color, &fill) != Ok || !fill) return;
    float maxR = (w < h ? w : h) * 0.5f;
    if (radius <= 0.0f) {
        GdipFillRectangle(g, (GpBrush *)fill, x, y, w, h);
    } else {
        if (radius > maxR) radius = maxR;
        float d = radius * 2.0f;
        GpPath *path = NULL;
        if (GdipCreatePath(FillModeAlternate, &path) == Ok && path) {
            GdipAddPathArc(path, x, y, d, d, 180.0f, 90.0f);
            GdipAddPathArc(path, x + w - d, y, d, d, 270.0f, 90.0f);
            GdipAddPathArc(path, x + w - d, y + h - d, d, d, 0.0f, 90.0f);
            GdipAddPathArc(path, x, y + h - d, d, d, 90.0f, 90.0f);
            GdipClosePathFigure(path);
            GdipFillPath(g, (GpBrush *)fill, path);
            GdipDeletePath(path);
        }
    }
    GdipDeleteBrush((GpBrush *)fill);
}

static void fill_round(GpGraphics *g, RECT r, float radius, DWORD color) {
    fill_round_f(g, (float)r.left, (float)r.top,
                 (float)(r.right - r.left), (float)(r.bottom - r.top), radius, color);
}

static void stroke_round_f(GpGraphics *g, float x, float y, float w, float h,
                           float radius, float penW, DWORD color) {
    if (w <= 0.0f || h <= 0.0f) return;
    float maxR = (w < h ? w : h) * 0.5f;
    if (radius > maxR) radius = maxR;
    float d = radius * 2.0f;
    GpPen *pen = NULL;
    if (GdipCreatePen1(color, penW, UnitPixel, &pen) != Ok || !pen) return;
    GpPath *path = NULL;
    if (GdipCreatePath(FillModeAlternate, &path) == Ok && path) {
        GdipAddPathArc(path, x, y, d, d, 180.0f, 90.0f);
        GdipAddPathArc(path, x + w - d, y, d, d, 270.0f, 90.0f);
        GdipAddPathArc(path, x + w - d, y + h - d, d, d, 0.0f, 90.0f);
        GdipAddPathArc(path, x, y + h - d, d, d, 90.0f, 90.0f);
        GdipClosePathFigure(path);
        GdipDrawPath(g, pen, path);
        GdipDeletePath(path);
    }
    GdipDeletePen(pen);
}

static void stroke_round(GpGraphics *g, RECT r, float radius, float penW, DWORD color) {
    stroke_round_f(g, (float)r.left, (float)r.top,
                   (float)(r.right - r.left), (float)(r.bottom - r.top), radius, penW, color);
}

static void fill_circle(GpGraphics *g, float cx, float cy, float r, DWORD color) {
    GpSolidFill *fill = NULL;
    if (GdipCreateSolidFill(color, &fill) != Ok || !fill) return;
    GdipFillEllipse(g, (GpBrush *)fill, cx - r, cy - r, r * 2, r * 2);
    GdipDeleteBrush((GpBrush *)fill);
}

static void stroke_circle(GpGraphics *g, float cx, float cy, float r, float w, DWORD color) {
    GpPen *pen = NULL;
    if (GdipCreatePen1(color, w, UnitPixel, &pen) != Ok || !pen) return;
    GdipDrawEllipse(g, pen, cx - r, cy - r, r * 2, r * 2);
    GdipDeletePen(pen);
}

static void draw_text_cached(HDC dc, const wchar_t *text, RECT r, int fontId,
                             DWORD color, UINT align) {
    HFONT f = font_get(fontId);
    HGDIOBJ old = f ? SelectObject(dc, f) : NULL;
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB((color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF));
    DrawTextW(dc, text, -1, &r, align | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    if (old) SelectObject(dc, old);
}

static void gdip_draw_text(GpGraphics *g, const wchar_t *text,
                           float x, float y, float w, float h,
                           float pxSize, int bold, DWORD color, StringAlignment hAlign) {
    GpFontFamily *fam = NULL;
    if (GdipCreateFontFamilyFromName(L"Microsoft YaHei UI", NULL, &fam) != Ok || !fam) {
        if (GdipGetGenericFontFamilySansSerif(&fam) != Ok || !fam) return;
    }
    GpFont *font = NULL;
    INT style = bold ? FontStyleBold : FontStyleRegular;
    if (GdipCreateFont(fam, pxSize, style, UnitPixel, &font) == Ok && font) {
        GpStringFormat *sf = NULL;
        if (GdipCreateStringFormat(0, 0, &sf) == Ok && sf) {
            GdipSetStringFormatAlign(sf, hAlign);
            GdipSetStringFormatLineAlign(sf, StringAlignmentCenter);
            GdipSetStringFormatFlags(sf, StringFormatFlagsNoWrap);
            GpSolidFill *brush = NULL;
            if (GdipCreateSolidFill(color, &brush) == Ok && brush) {
                RectF rf = {x, y, w, h};
                GdipSetTextRenderingHint(g, TextRenderingHintAntiAlias);
                GdipDrawString(g, text, -1, font, &rf, sf, (GpBrush *)brush);
                GdipDeleteBrush((GpBrush *)brush);
            }
            GdipDeleteStringFormat(sf);
        }
        GdipDeleteFont(font);
    }
    GdipDeleteFontFamily(fam);
}

/* ---------------- 准星绘制（8 种原创矢量造型） ---------------- */
static int crosshair_half_extent(float r, float penW, int style, float gap, int centerDot, int outline) {
    float extent = r;
    if (style == 3) {
        float d = gap + r * 0.55f;
        float dr = penW * 1.15f + 1.2f + (outline ? 1.2f : 0.0f);
        if (d + dr > extent) extent = d + dr;
    } else if (style == 6) {
        float dr = r * 0.36f + penW * 0.6f + (outline ? 1.5f : 0.0f);
        extent = dr > 8.0f ? dr : 8.0f;
    }
    if (centerDot) {
        float dr = penW * 0.85f + 0.8f + (outline ? 1.2f : 0.0f);
        if (dr > extent) extent = dr;
    }
    float extra = penW * 0.5f + (outline ? 2.0f : 0.0f) + 6.0f;
    return (int)ceilf(extent + extra);
}

static void draw_crosshair(GpGraphics *g, float cx, float cy, float r, float penW,
                           DWORD color, int style, float gap, int centerDot, int outline) {
    GdipSetSmoothingMode(g, SmoothingModeAntiAlias);
    DWORD alphaPct = ((color >> 24) & 0xFF) * 100 / 255;
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 0 && !outline) continue;
        DWORD c = (pass == 0) ? argb_alpha(0xFF000000, (int)(55 * alphaPct / 100)) : color;
        float w = (pass == 0) ? penW + 2.0f : penW;
        float dotPad = (pass == 0) ? 1.2f : 0.0f;
        GpPen *pen = NULL;
        if (GdipCreatePen1(c, w, UnitPixel, &pen) != Ok || !pen) continue;
        GdipSetPenStartCap(pen, LineCapRound);
        GdipSetPenEndCap(pen, LineCapRound);
        GdipSetPenLineJoin(pen, LineJoinRound);

        switch (style) {
        case 0: /* 十字：四向短线 + 中心留白 */
            if (gap < r) {
                GdipDrawLine(g, pen, cx - r, cy, cx - gap, cy);
                GdipDrawLine(g, pen, cx + gap, cy, cx + r, cy);
                GdipDrawLine(g, pen, cx, cy - r, cx, cy - gap);
                GdipDrawLine(g, pen, cx, cy + gap, cx, cy + r);
            }
            break;
        case 1: { /* 圆环：细环 + 环外四刻度 */
            float rr = r * 0.72f;
            GdipDrawEllipse(g, pen, cx - rr, cy - rr, rr * 2, rr * 2);
            float t0 = rr + gap * 0.6f + 2.0f;
            if (t0 < r) {
                GdipDrawLine(g, pen, cx - r, cy, cx - t0, cy);
                GdipDrawLine(g, pen, cx + t0, cy, cx + r, cy);
                GdipDrawLine(g, pen, cx, cy - r, cx, cy - t0);
                GdipDrawLine(g, pen, cx, cy + t0, cx, cy + r);
            }
            break;
        }
        case 2: { /* 取景：四角括号 */
            float arm = r * 0.48f;
            float x0 = cx - r, x1 = cx + r, y0 = cy - r, y1 = cy + r;
            GdipDrawLine(g, pen, x0, y0 + arm, x0, y0); GdipDrawLine(g, pen, x0, y0, x0 + arm, y0);
            GdipDrawLine(g, pen, x1 - arm, y0, x1, y0); GdipDrawLine(g, pen, x1, y0, x1, y0 + arm);
            GdipDrawLine(g, pen, x1, y1 - arm, x1, y1); GdipDrawLine(g, pen, x1, y1, x1 - arm, y1);
            GdipDrawLine(g, pen, x0 + arm, y1, x0, y1); GdipDrawLine(g, pen, x0, y1, x0, y1 - arm);
            break;
        }
        case 3: { /* 四点：呼吸四点 */
            float d = gap + r * 0.55f;
            float dr = penW * 1.15f + 1.2f + dotPad;
            GpSolidFill *fill = NULL;
            if (GdipCreateSolidFill(c, &fill) == Ok && fill) {
                const float pts[4][2] = {{cx - d, cy}, {cx + d, cy}, {cx, cy - d}, {cx, cy + d}};
                for (int i = 0; i < 4; i++)
                    GdipFillEllipse(g, (GpBrush *)fill, pts[i][0] - dr, pts[i][1] - dr, dr * 2, dr * 2);
                GdipDeleteBrush((GpBrush *)fill);
            }
            break;
        }
        case 4: { /* 菱形 */
            GpPointF pts[4] = {{cx, cy - r}, {cx + r, cy}, {cx, cy + r}, {cx - r, cy}};
            GdipDrawPolygon(g, pen, pts, 4);
            break;
        }
        case 5: /* T 型：去上臂，适合爆头线预瞄 */
            if (gap < r) {
                GdipDrawLine(g, pen, cx - r, cy, cx - gap, cy);
                GdipDrawLine(g, pen, cx + gap, cy, cx + r, cy);
                GdipDrawLine(g, pen, cx, cy + gap, cx, cy + r);
            }
            break;
        case 6: { /* 圆点：纯净实心瞄点 */
            float dr = r * 0.24f + penW * 0.5f + dotPad;
            GpSolidFill *fill = NULL;
            if (GdipCreateSolidFill(c, &fill) == Ok && fill) {
                GdipFillEllipse(g, (GpBrush *)fill, cx - dr, cy - dr, dr * 2, dr * 2);
                GdipDeleteBrush((GpBrush *)fill);
            }
            break;
        }
        case 7:
        default: { /* 狙击：Mil-Dot 分划十字 */
            if (gap < r) {
                GdipDrawLine(g, pen, cx - r, cy, cx - gap, cy);
                GdipDrawLine(g, pen, cx + gap, cy, cx + r, cy);
                GdipDrawLine(g, pen, cx, cy - r, cx, cy - gap);
                GdipDrawLine(g, pen, cx, cy + gap, cx, cy + r);
            }
            float tickH = r * 0.14f;
            if (tickH < 2.2f) tickH = 2.2f;
            for (int k = 1; k <= 2; k++) {
                float d = gap + (r - gap) * (k / 3.0f);
                if (d <= gap + 1.0f || d >= r - 1.0f) continue;
                GdipDrawLine(g, pen, cx - d, cy - tickH, cx - d, cy + tickH);
                GdipDrawLine(g, pen, cx + d, cy - tickH, cx + d, cy + tickH);
                GdipDrawLine(g, pen, cx - tickH, cy - d, cx + tickH, cy - d);
                GdipDrawLine(g, pen, cx - tickH, cy + d, cx + tickH, cy + d);
            }
            break;
        }
        }
        if (centerDot && style != 6) {
            float dr = penW * 0.85f + 0.8f + dotPad;
            GpSolidFill *fill = NULL;
            if (GdipCreateSolidFill(c, &fill) == Ok && fill) {
                GdipFillEllipse(g, (GpBrush *)fill, cx - dr, cy - dr, dr * 2, dr * 2);
                GdipDeleteBrush((GpBrush *)fill);
            }
        }
        GdipDeletePen(pen);
    }
}

/* ---------------- 准星叠加窗口 ---------------- */
static void overlay_move_only(void) {
    if (!g_overlay || !g_visible || g_adsHidden) return;
    Preset *p = cur_preset();
    RECT mon = g_monitors[g_cfg.monitor];
    int cx = (mon.left + mon.right) / 2 + p->dx;
    int cy = (mon.top + mon.bottom) / 2 + p->dy;
    SetWindowPos(g_overlay, HWND_TOPMOST,
                 cx - g_crossBuf.w / 2, cy - g_crossBuf.h / 2,
                 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
}

static void overlay_update(void) {
    if (!g_overlay) return;
    if (!g_visible || g_adsHidden) {
        ShowWindow(g_overlay, SW_HIDE);
        return;
    }

    Preset *p = cur_preset();
    GpImage *png = png_cache_get(p);
    float effGap = (float)p->gap + g_bloomOffset;
    float effSize = (float)p->size + (png ? g_bloomOffset * 0.5f : 0.0f);
    int half = png
        ? (int)ceilf(effSize + 8.0f)
        : crosshair_half_extent(effSize, (float)p->thickness, p->style, effGap, p->centerDot, p->outline);
    int w = half * 2;
    RECT mon = g_monitors[g_cfg.monitor];
    int cx = (mon.left + mon.right) / 2 + p->dx;
    int cy = (mon.top + mon.bottom) / 2 + p->dy;

    HDC screen = GetDC(NULL);
    if (!screen) return;
    if (lbuf_ensure(&g_crossBuf, screen, w, w)) {
        GpBitmap *gdipBmp = NULL;
        GpGraphics *g = NULL;
        if (lbuf_begin_gdip(&g_crossBuf, &gdipBmp, &g)) {
            if (png) {
                draw_custom_png(g, png, w / 2.0f, w / 2.0f, effSize, p->opacity);
            } else {
                draw_crosshair(g, w / 2.0f, w / 2.0f, (float)p->size, (float)p->thickness,
                               argb_alpha(palette[p->color], p->opacity),
                               p->style, effGap, p->centerDot, p->outline);
            }
            GdipDeleteGraphics(g);
            GdipDisposeImage((GpImage *)gdipBmp);

            POINT dst = {cx - w / 2, cy - w / 2};
            SIZE sz = {w, w};
            POINT src = {0, 0};
            BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            UpdateLayeredWindow(g_overlay, screen, &dst, &sz, g_crossBuf.memDC,
                                &src, 0, &blend, ULW_ALPHA);
        }
    }
    ReleaseDC(NULL, screen);

    ShowWindow(g_overlay, SW_SHOWNOACTIVATE);
    SetWindowPos(g_overlay, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

/* ---------------- 实时帧率采集（ETW: DXGI + D3D9，零注入） ---------------- */
static const GUID GUID_DXGI_PROVIDER = {
    0xCA11C036, 0x0102, 0x4A2D, {0xA6, 0xAD, 0xF0, 0x3C, 0xFE, 0xD5, 0xD3, 0xC9}
};
static const GUID GUID_D3D9_PROVIDER = {
    0x783ACA0A, 0x790E, 0x4D7F, {0x84, 0x51, 0xAA, 0x85, 0x05, 0x11, 0xC6, 0xB9}
};

#define FPS_STATE_OFF     0
#define FPS_STATE_RUNNING 1
#define FPS_STATE_NO_PERM 2
#define FPS_STATE_ERROR   3

typedef struct {
    ULONGLONG key;
    LONGLONG lastQpc;
    DWORD hits;
} SwapSlot;

typedef struct {
    CRITICAL_SECTION lock;
    int lockInit;
    LONGLONG qpcFreq;
    DWORD selfPid;
    DWORD targetPid;
    DWORD lastTargetPid;
    LONGLONG frames[FPS_RING_SIZE];
    DWORD head, count;
    LONGLONG lastFrameQpc;
    SwapSlot slots[SC_SLOTS];
    ULONGLONG bestScKey;
    int state;
    ULONG lastErr;
    double fps, frameMs, low1Fps;
    float graphMs[GRAPH_SAMPLES];
    int graphCount;
    DWORD refreshHz;
    TRACEHANDLE sessionHandle;
    TRACEHANDLE consumerHandle;
    HANDLE thread;
    volatile LONG stopping;
} FpsMonitor;

static FpsMonitor g_fps = {0};

static int guid_eq(const GUID *a, const GUID *b) {
    return memcmp(a, b, sizeof(GUID)) == 0;
}

static void fps_reset_samples_locked(void) {
    g_fps.head = 0;
    g_fps.count = 0;
    g_fps.lastFrameQpc = 0;
    g_fps.bestScKey = 0;
    memset(g_fps.slots, 0, sizeof(g_fps.slots));
}

static void WINAPI fps_event_cb(PEVENT_RECORD rec) {
    if (!rec || g_fps.stopping) return;
    USHORT id = rec->EventHeader.EventDescriptor.Id;
    int isDxgi = guid_eq(&rec->EventHeader.ProviderId, &GUID_DXGI_PROVIDER);
    int isD3d9 = !isDxgi && guid_eq(&rec->EventHeader.ProviderId, &GUID_D3D9_PROVIDER);
    if (!isDxgi && !isD3d9) return;
    if (isDxgi && id != 42 && id != 55) return;
    if (isD3d9 && id != 1) return;

    DWORD pid = rec->EventHeader.ProcessId;
    if (pid == 0 || pid == g_fps.selfPid) return;
    if (pid != (DWORD)InterlockedCompareExchange((volatile LONG *)&g_fps.targetPid, 0, 0)) return;

    LONGLONG ts = rec->EventHeader.TimeStamp.QuadPart;
    ULONGLONG scPtr = 0;
    if (isDxgi && rec->UserData && rec->UserDataLength >= sizeof(ULONGLONG)) {
        memcpy(&scPtr, rec->UserData, sizeof(ULONGLONG));
    }
    ULONGLONG key = ((ULONGLONG)(isD3d9 ? 1 : 0) << 63) | (scPtr & 0x7FFFFFFFFFFFFFFFULL);

    EnterCriticalSection(&g_fps.lock);
    if (pid != g_fps.lastTargetPid) {
        g_fps.lastTargetPid = pid;
        fps_reset_samples_locked();
    }
    int slot = -1, oldestSlot = 0;
    for (int i = 0; i < SC_SLOTS; i++) {
        if (g_fps.slots[i].hits > 0 && g_fps.slots[i].key == key) { slot = i; break; }
        if (g_fps.slots[i].lastQpc < g_fps.slots[oldestSlot].lastQpc) oldestSlot = i;
    }
    if (slot < 0) {
        slot = oldestSlot;
        g_fps.slots[slot].key = key;
        g_fps.slots[slot].hits = 0;
    }
    g_fps.slots[slot].hits++;
    g_fps.slots[slot].lastQpc = ts;

    LONGLONG staleCut = ts - (g_fps.qpcFreq * 3 / 2);
    DWORD bestHits = 0;
    ULONGLONG bestKey = key;
    for (int i = 0; i < SC_SLOTS; i++) {
        if (g_fps.slots[i].hits > 0 && g_fps.slots[i].lastQpc < staleCut) {
            g_fps.slots[i].hits = 0;
            g_fps.slots[i].key = 0;
        }
        if (g_fps.slots[i].hits > bestHits) {
            bestHits = g_fps.slots[i].hits;
            bestKey = g_fps.slots[i].key;
        }
    }
    if (bestKey != g_fps.bestScKey) {
        g_fps.bestScKey = bestKey;
        g_fps.head = 0;
        g_fps.count = 0;
        g_fps.lastFrameQpc = 0;
    }
    if (key == g_fps.bestScKey) {
        if (g_fps.lastFrameQpc == 0 || ts > g_fps.lastFrameQpc + g_fps.qpcFreq / 6600) {
            g_fps.frames[g_fps.head] = ts;
            g_fps.head = (g_fps.head + 1) % FPS_RING_SIZE;
            if (g_fps.count < FPS_RING_SIZE) g_fps.count++;
            g_fps.lastFrameQpc = ts;
        }
    }
    LeaveCriticalSection(&g_fps.lock);
}

static DWORD WINAPI fps_etw_thread(LPVOID param) {
    (void)param;
    TRACEHANDLE ch = g_fps.consumerHandle;
    if (ch && ch != INVALID_PROCESSTRACE_HANDLE) {
        ProcessTrace(&ch, 1, NULL, NULL);
    }
    return 0;
}

typedef struct {
    EVENT_TRACE_PROPERTIES p;
    wchar_t name[64];
} TracePropsBuf;

static void trace_props_init(TracePropsBuf *buf) {
    memset(buf, 0, sizeof(*buf));
    buf->p.Wnode.BufferSize = sizeof(*buf);
    buf->p.Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    buf->p.Wnode.ClientContext = 1;
    buf->p.BufferSize = 64;
    buf->p.MinimumBuffers = 2;
    buf->p.MaximumBuffers = 16;
    buf->p.FlushTimer = 1;
    buf->p.LogFileMode = EVENT_TRACE_REAL_TIME_MODE;
    buf->p.LoggerNameOffset = (ULONG)offsetof(TracePropsBuf, name);
}

static void fps_stop(void) {
    if (g_fps.thread || g_fps.sessionHandle || g_fps.consumerHandle) {
        InterlockedExchange(&g_fps.stopping, 1);
        if (g_fps.sessionHandle) {
            TracePropsBuf stopProps;
            trace_props_init(&stopProps);
            ControlTraceW(g_fps.sessionHandle, NULL, &stopProps.p, EVENT_TRACE_CONTROL_STOP);
            g_fps.sessionHandle = 0;
        }
        if (g_fps.consumerHandle && g_fps.consumerHandle != INVALID_PROCESSTRACE_HANDLE) {
            CloseTrace(g_fps.consumerHandle);
            g_fps.consumerHandle = 0;
        }
        if (g_fps.thread) {
            WaitForSingleObject(g_fps.thread, 2000);
            CloseHandle(g_fps.thread);
            g_fps.thread = NULL;
        }
    }
    if (g_fps.lockInit) {
        EnterCriticalSection(&g_fps.lock);
        fps_reset_samples_locked();
        LeaveCriticalSection(&g_fps.lock);
    }
    g_fps.fps = 0.0;
    g_fps.frameMs = 0.0;
    g_fps.low1Fps = 0.0;
    g_fps.graphCount = 0;
    g_fps.state = FPS_STATE_OFF;
    g_fps.lastErr = 0;
}

static int fps_start(void) {
    if (g_fps.state == FPS_STATE_RUNNING) return 1;
    fps_stop();
    if (!g_fps.lockInit) {
        InitializeCriticalSection(&g_fps.lock);
        g_fps.lockInit = 1;
    }
    LARGE_INTEGER fq;
    QueryPerformanceFrequency(&fq);
    g_fps.qpcFreq = fq.QuadPart > 0 ? fq.QuadPart : 1;
    g_fps.selfPid = GetCurrentProcessId();
    g_fps.refreshHz = get_refresh_hz();
    InterlockedExchange(&g_fps.stopping, 0);

    TracePropsBuf props;
    trace_props_init(&props);
    TRACEHANDLE sh = 0;
    ULONG rc = StartTraceW(&sh, FPS_ETW_SESSION, &props.p);
    if (rc == ERROR_ALREADY_EXISTS) {
        TracePropsBuf stopProps;
        trace_props_init(&stopProps);
        ControlTraceW(0, FPS_ETW_SESSION, &stopProps.p, EVENT_TRACE_CONTROL_STOP);
        trace_props_init(&props);
        rc = StartTraceW(&sh, FPS_ETW_SESSION, &props.p);
    }
    if (rc != ERROR_SUCCESS) {
        g_fps.lastErr = rc;
        g_fps.state = (rc == ERROR_ACCESS_DENIED) ? FPS_STATE_NO_PERM : FPS_STATE_ERROR;
        return 0;
    }
    g_fps.sessionHandle = sh;

    rc = EnableTraceEx2(sh, &GUID_DXGI_PROVIDER, EVENT_CONTROL_CODE_ENABLE_PROVIDER,
                        TRACE_LEVEL_INFORMATION, 0x2ULL, 0, 0, NULL);
    ULONG rc9 = EnableTraceEx2(sh, &GUID_D3D9_PROVIDER, EVENT_CONTROL_CODE_ENABLE_PROVIDER,
                               TRACE_LEVEL_INFORMATION, 0x2ULL, 0, 0, NULL);
    if (rc != ERROR_SUCCESS && rc9 != ERROR_SUCCESS) {
        g_fps.lastErr = rc;
        fps_stop();
        g_fps.state = (rc == ERROR_ACCESS_DENIED) ? FPS_STATE_NO_PERM : FPS_STATE_ERROR;
        return 0;
    }

    EVENT_TRACE_LOGFILEW log;
    memset(&log, 0, sizeof(log));
    log.LoggerName = (LPWSTR)FPS_ETW_SESSION;
    log.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
    log.EventRecordCallback = fps_event_cb;
    TRACEHANDLE ch = OpenTraceW(&log);
    if (ch == INVALID_PROCESSTRACE_HANDLE) {
        g_fps.lastErr = GetLastError();
        fps_stop();
        g_fps.state = FPS_STATE_ERROR;
        return 0;
    }
    g_fps.consumerHandle = ch;
    g_fps.thread = CreateThread(NULL, 0, fps_etw_thread, NULL, 0, NULL);
    if (!g_fps.thread) {
        g_fps.lastErr = GetLastError();
        fps_stop();
        g_fps.state = FPS_STATE_ERROR;
        return 0;
    }
    g_fps.state = FPS_STATE_RUNNING;
    g_fps.lastErr = 0;
    return 1;
}

static int dbl_cmp(const void *a, const void *b) {
    double da = *(const double *)a, db = *(const double *)b;
    return (da > db) - (da < db);
}

static void fps_sample_update(void) {
    if (g_fps.state != FPS_STATE_RUNNING) return;
    HWND fg = GetForegroundWindow();
    if (fg && fg != g_settings && fg != g_overlay && fg != g_fpsOverlay && fg != g_editDlg) {
        DWORD pid = 0;
        GetWindowThreadProcessId(fg, &pid);
        if (pid != 0 && pid != g_fps.selfPid) {
            InterlockedExchange((volatile LONG *)&g_fps.targetPid, (LONG)pid);
        }
    }

    LARGE_INTEGER nowLi;
    QueryPerformanceCounter(&nowLi);
    LONGLONG now = nowLi.QuadPart;
    double freq = (double)g_fps.qpcFreq;
    double fps = 0.0, ms = 0.0, low1 = 0.0;
    LONGLONG localTs[FPS_RING_SIZE];
    DWORD nLocal = 0;
    LONGLONG lastQpc = 0;

    EnterCriticalSection(&g_fps.lock);
    lastQpc = g_fps.lastFrameQpc;
    if (g_fps.count >= 2 && lastQpc > 0 && (double)(now - lastQpc) <= freq * 1.5) {
        LONGLONG cut = now - (LONGLONG)(freq * 1.2);
        DWORD total = g_fps.count;
        for (DWORD i = 0; i < total; i++) {
            DWORD idx = (g_fps.head + FPS_RING_SIZE - 1 - i) % FPS_RING_SIZE;
            LONGLONG t = g_fps.frames[idx];
            if (t < cut) break;
            localTs[nLocal++] = t;
        }
    }
    LeaveCriticalSection(&g_fps.lock);

    g_fps.graphCount = 0;
    if (nLocal >= 2) {
        LONGLONG newest = localTs[0];
        LONGLONG oldest = localTs[nLocal - 1];
        double gapSinceLast = (double)(now - newest) / freq;
        double span = (double)(newest - oldest) / freq;
        if (gapSinceLast > 0.25) span = (double)(now - oldest) / freq;
        if (span > 0.01) {
            fps = (double)(nLocal - 1) / span;
            ms = 1000.0 / fps;
        }
        /* 生成迷你帧时间曲线（从旧到新） */
        DWORD avail = nLocal - 1;
        DWORD take = avail < GRAPH_SAMPLES ? avail : GRAPH_SAMPLES;
        for (DWORD i = 0; i < take; i++) {
            DWORD k = take - 1 - i; /* 旧 -> 新 */
            double d = (double)(localTs[k] - localTs[k + 1]) * 1000.0 / freq;
            g_fps.graphMs[i] = (float)(d > 0.0 ? (d > 50.0 ? 50.0 : d) : 0.0);
        }
        g_fps.graphCount = (int)take;

        if (nLocal >= 4) {
            double deltas[FPS_RING_SIZE];
            DWORD nd = 0;
            for (DWORD i = 0; i + 1 < nLocal; i++) {
                double d = (double)(localTs[i] - localTs[i + 1]) * 1000.0 / freq;
                if (d > 0.05 && d < 5000.0) deltas[nd++] = d;
            }
            if (nd >= 4) {
                qsort(deltas, nd, sizeof(double), dbl_cmp);
                DWORD p99 = (DWORD)((nd - 1) * 99 / 100);
                if (deltas[p99] > 0.05) low1 = 1000.0 / deltas[p99];
            }
        }
    }
    g_fps.fps = fps;
    g_fps.frameMs = ms;
    g_fps.low1Fps = low1;
}

/* ---------------- FPS 角落 / 自由拖拽 HUD ---------------- */
static void fps_overlay_apply_exstyle(void) {
    if (!g_fpsOverlay) return;
    LONG_PTR ex = GetWindowLongPtrW(g_fpsOverlay, GWL_EXSTYLE);
    if (g_fpsUnlocked) {
        ex &= ~(WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
    } else {
        ex |= (WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
    }
    SetWindowLongPtrW(g_fpsOverlay, GWL_EXSTYLE, ex);
    SetWindowPos(g_fpsOverlay, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

static void fps_overlay_draw_sparkline(GpGraphics *g, float x, float y, float w, float h, DWORD color) {
    if (g_fps.graphCount < 2 || w < 10.0f || h < 8.0f) return;
    float maxMs = 20.0f;
    for (int i = 0; i < g_fps.graphCount; i++) {
        if (g_fps.graphMs[i] > maxMs) maxMs = g_fps.graphMs[i];
    }
    if (maxMs > 50.0f) maxMs = 50.0f;
    GpPointF pts[GRAPH_SAMPLES];
    int n = g_fps.graphCount;
    for (int i = 0; i < n; i++) {
        float px = x + w * (float)i / (float)(n - 1);
        float norm = g_fps.graphMs[i] / maxMs;
        if (norm > 1.0f) norm = 1.0f;
        pts[i].X = px;
        pts[i].Y = y + h - norm * h;
    }
    GpPen *pen = NULL;
    if (GdipCreatePen1(color, 1.4f, UnitPixel, &pen) == Ok && pen) {
        GdipSetPenLineJoin(pen, LineJoinRound);
        GdipDrawLines(g, pen, pts, n);
        GdipDeletePen(pen);
    }
}

static void fps_overlay_update(void) {
    if (!g_fpsOverlay) return;
    if (!g_cfg.showFps) {
        ShowWindow(g_fpsOverlay, SW_HIDE);
        return;
    }

    float hs = g_scale * ((float)g_cfg.fpsScale / 100.0f);
    wchar_t mainText[32];
    wchar_t detailText[64];
    detailText[0] = L'\0';
    DWORD dotColor = 0xFF98989D;

    if (g_fps.state == FPS_STATE_NO_PERM) {
        copy_wstr(mainText, 32, L"需权限");
        if (g_fps.refreshHz > 0) swprintf(detailText, 64, L"%lu Hz", (unsigned long)g_fps.refreshHz);
        else copy_wstr(detailText, 64, L"管理员");
        dotColor = 0xFFFF9F0A;
    } else if (g_fps.state == FPS_STATE_ERROR) {
        copy_wstr(mainText, 32, L"FPS 错误");
        swprintf(detailText, 64, L"#%lu", (unsigned long)g_fps.lastErr);
        dotColor = 0xFFFF453A;
    } else if (g_fps.fps > 0.5) {
        int f = (int)(g_fps.fps + 0.5);
        swprintf(mainText, 32, L"%d FPS", f);
        dotColor = f >= 60 ? 0xFF30D158 : (f >= 30 ? 0xFFFF9F0A : 0xFFFF453A);
        if (g_cfg.fpsShowMs && g_cfg.fpsShowLow1 && g_fps.low1Fps > 0.5) {
            swprintf(detailText, 64, L"%.1fms · 1%% %d", g_fps.frameMs, (int)(g_fps.low1Fps + 0.5));
        } else if (g_cfg.fpsShowMs) {
            swprintf(detailText, 64, L"%.1f ms", g_fps.frameMs);
        } else if (g_cfg.fpsShowLow1 && g_fps.low1Fps > 0.5) {
            swprintf(detailText, 64, L"1%%低 %d", (int)(g_fps.low1Fps + 0.5));
        }
    } else {
        copy_wstr(mainText, 32, L"-- FPS");
        if (g_fps.refreshHz > 0) swprintf(detailText, 64, L"%lu Hz", (unsigned long)g_fps.refreshHz);
        else copy_wstr(detailText, 64, L"等待");
    }

    int hasDetail = detailText[0] != L'\0';
    int hasGraph = g_cfg.fpsShowGraph && g_fps.graphCount >= 2;
    float baseW = hasDetail ? (g_cfg.fpsShowMs && g_cfg.fpsShowLow1 ? 186.0f : 154.0f) : 100.0f;
    float baseH = hasGraph ? 50.0f : 30.0f;
    int w = (int)(baseW * hs + 0.5f);
    int h = (int)(baseH * hs + 0.5f);
    int topH = (int)(30.0f * hs + 0.5f);

    RECT mon = g_monitors[g_cfg.monitor];
    int margin = S(16);
    int x, y;
    if (g_cfg.fpsCorner == 4) {
        x = mon.left + g_cfg.fpsX;
        y = mon.top + g_cfg.fpsY;
        x = clampi(x, mon.left, mon.right - w);
        y = clampi(y, mon.top, mon.bottom - h);
    } else {
        x = (g_cfg.fpsCorner == 0 || g_cfg.fpsCorner == 2) ? mon.left + margin : mon.right - w - margin;
        y = (g_cfg.fpsCorner == 0 || g_cfg.fpsCorner == 1) ? mon.top + margin : mon.bottom - h - margin;
    }

    DWORD pillBg = argb_alpha(0xFF101012, g_cfg.fpsOpacity);
    DWORD borderCol = g_fpsUnlocked ? 0xFF0A84FF : argb_alpha(0xFFFFFFFF, 16);
    float borderW = g_fpsUnlocked ? 1.8f : 1.0f;

    HDC screen = GetDC(NULL);
    if (!screen) return;
    if (lbuf_ensure(&g_fpsBuf, screen, w, h)) {
        GpBitmap *gdipBmp = NULL;
        GpGraphics *g = NULL;
        if (lbuf_begin_gdip(&g_fpsBuf, &gdipBmp, &g)) {
            fill_round_f(g, 1.0f, 1.0f, (float)w - 2.0f, (float)h - 2.0f, 10.0f * hs, pillBg);
            stroke_round_f(g, 1.0f, 1.0f, (float)w - 2.0f, (float)h - 2.0f, 10.0f * hs, borderW, borderCol);
            fill_circle(g, 13.0f * hs, topH * 0.5f, 3.5f * hs, dotColor);
            gdip_draw_text(g, mainText, 21.0f * hs, 0.0f, 70.0f * hs, (float)topH,
                           12.0f * hs, 1, 0xFFFFFFFF, StringAlignmentNear);
            if (hasDetail) {
                gdip_draw_text(g, detailText, 86.0f * hs, 0.0f, (float)w - 96.0f * hs, (float)topH,
                               10.0f * hs, 0, 0xCCFFFFFF, StringAlignmentFar);
            }
            if (hasGraph) {
                fill_round_f(g, 10.0f * hs, (float)topH - 1.0f * hs, (float)w - 20.0f * hs,
                             1.0f, 0.0f, 0x22FFFFFF);
                fps_overlay_draw_sparkline(g, 10.0f * hs, (float)topH + 2.0f * hs,
                                           (float)w - 20.0f * hs, (float)(h - topH) - 7.0f * hs,
                                           dotColor);
            }
            GdipDeleteGraphics(g);
            GdipDisposeImage((GpImage *)gdipBmp);

            POINT dst = {x, y};
            SIZE sz = {w, h};
            POINT src = {0, 0};
            BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            UpdateLayeredWindow(g_fpsOverlay, screen, &dst, &sz, g_fpsBuf.memDC,
                                &src, 0, &blend, ULW_ALPHA);
        }
    }
    ReleaseDC(NULL, screen);

    ShowWindow(g_fpsOverlay, SW_SHOWNOACTIVATE);
    SetWindowPos(g_fpsOverlay, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

/* ---------------- 定时器同步 & 管理员重启 ---------------- */
static void timers_sync(void) {
    if (!g_overlay) return;
    Preset *p = cur_preset();
    if (p->hideOnAds) SetTimer(g_overlay, TIMER_ADS, ADS_MS, NULL);
    else { KillTimer(g_overlay, TIMER_ADS); g_adsHidden = 0; }

    if (p->fireBloom) SetTimer(g_overlay, TIMER_BLOOM, BLOOM_MS, NULL);
    else { KillTimer(g_overlay, TIMER_BLOOM); g_bloomOffset = 0.0f; }

    if (g_cfg.showFps) SetTimer(g_overlay, TIMER_FPS, FPS_MS, NULL);
    else KillTimer(g_overlay, TIMER_FPS);
}

static void fps_apply_state(void) {
    if (g_cfg.showFps) {
        fps_start();
        fps_sample_update();
    } else {
        g_fpsUnlocked = 0;
        fps_overlay_apply_exstyle();
        fps_stop();
    }
    timers_sync();
    fps_overlay_update();
}

static void relaunch_as_admin(void) {
    wchar_t exePath[MAX_PATH];
    DWORD n = GetModuleFileNameW(NULL, exePath, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return;
    g_cfg.showFps = 1;
    config_save();
    HINSTANCE res = ShellExecuteW(NULL, L"runas", exePath, L"--restart-fps", NULL, SW_SHOWNORMAL);
    if ((INT_PTR)res > 32) {
        DestroyWindow(g_overlay);
    }
}

/* ---------------- 热键管理 ---------------- */
static void hotkeys_unregister_all(void) {
    if (!g_overlay) return;
    for (int i = 0; i < HK_COUNT; i++) UnregisterHotKey(g_overlay, i + 1);
}

static void hotkeys_register_all(void) {
    if (!g_overlay) return;
    hotkeys_unregister_all();
    for (int i = 0; i < HK_COUNT; i++) {
        HotkeyBind b = g_cfg.hotkeys[i];
        if (b.vk == 0) {
            g_hkOk[i] = 2; /* 未绑定 */
        } else {
            g_hkOk[i] = RegisterHotKey(g_overlay, i + 1, b.mod | MOD_NOREPEAT, b.vk) ? 1 : 0;
        }
    }
}

static int hotkeys_conflict_count(void) {
    int c = 0;
    for (int i = 0; i < HK_COUNT; i++) if (g_hkOk[i] == 0) c++;
    return c;
}

static void format_hotkey(HotkeyBind b, wchar_t *out, size_t n) {
    if (!b.vk) { copy_wstr(out, n, L"未绑定"); return; }
    out[0] = L'\0';
    if (b.mod & MOD_CONTROL) wcscat(out, L"Ctrl+");
    if (b.mod & MOD_ALT)     wcscat(out, L"Alt+");
    if (b.mod & MOD_SHIFT)   wcscat(out, L"Shift+");
    if (b.mod & MOD_WIN)     wcscat(out, L"Win+");

    wchar_t kn[32];
    switch (b.vk) {
    case VK_LEFT:  copy_wstr(kn, 32, L"←"); break;
    case VK_RIGHT: copy_wstr(kn, 32, L"→"); break;
    case VK_UP:    copy_wstr(kn, 32, L"↑"); break;
    case VK_DOWN:  copy_wstr(kn, 32, L"↓"); break;
    case VK_SPACE: copy_wstr(kn, 32, L"Space"); break;
    case VK_TAB:   copy_wstr(kn, 32, L"Tab"); break;
    case VK_RETURN:copy_wstr(kn, 32, L"Enter"); break;
    default:
        if ((b.vk >= '0' && b.vk <= '9') || (b.vk >= 'A' && b.vk <= 'Z')) {
            swprintf(kn, 32, L"%lc", (wint_t)b.vk);
        } else if (b.vk >= VK_F1 && b.vk <= VK_F24) {
            swprintf(kn, 32, L"F%u", b.vk - VK_F1 + 1);
        } else {
            UINT sc = MapVirtualKeyW(b.vk, MAPVK_VK_TO_VSC);
            if (!GetKeyNameTextW((LONG)(sc << 16), kn, 32)) {
                swprintf(kn, 32, L"0x%02X", b.vk);
            }
        }
        break;
    }
    if (wcslen(out) + wcslen(kn) + 1 <= n) wcscat(out, kn);
}

/* ---------------- 前台窗口检测（自动切换预设 + 置顶守护） ---------------- */
static void query_hwnd_exe(HWND hwnd, wchar_t *out, size_t outCount) {
    out[0] = L'\0';
    if (!hwnd) return;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == 0 || pid == GetCurrentProcessId()) return;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return;
    wchar_t full[MAX_PATH];
    DWORD len = MAX_PATH;
    if (QueryFullProcessImageNameW(h, 0, full, &len)) {
        copy_wstr(out, outCount, base_name(full));
    }
    CloseHandle(h);
}

static void preset_switch(int idx, int save);

static void CALLBACK on_foreground_event(HWINEVENTHOOK hook, DWORD event, HWND hwnd,
                                         LONG idObj, LONG idChild, DWORD thread, DWORD time) {
    (void)hook; (void)event; (void)idObj; (void)idChild; (void)thread; (void)time;
    if (!hwnd || hwnd == g_settings || hwnd == g_overlay || hwnd == g_fpsOverlay || hwnd == g_editDlg) return;

    wchar_t exe[64];
    query_hwnd_exe(hwnd, exe, 64);
    if (exe[0]) copy_wstr(g_lastFgExe, 64, exe);

    /* 事件驱动置顶守护（无轮询开销） */
    if (g_cfg.keepTopmost) {
        if (g_overlay && g_visible && !g_adsHidden) {
            SetWindowPos(g_overlay, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        if (g_fpsOverlay && g_cfg.showFps) {
            SetWindowPos(g_fpsOverlay, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
    }

    /* 按前台进程自动匹配预设 */
    if (g_cfg.autoPreset && exe[0]) {
        for (int i = 0; i < PRESET_N; i++) {
            if (g_cfg.presets[i].exe[0] && _wcsicmp(g_cfg.presets[i].exe, exe) == 0) {
                if (i != g_cfg.activePreset) preset_switch(i, 0);
                break;
            }
        }
    }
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
        DWORD n = GetModuleFileNameW(NULL, path + 1, MAX_PATH);
        if (n > 0 && n < MAX_PATH) {
            path[0] = L'"';
            path[n + 1] = L'"';
            path[n + 2] = L'\0';
            RegSetValueExW(key, L"ZhunCrosshair", 0, REG_SZ,
                           (const BYTE *)path, (DWORD)((n + 3) * sizeof(wchar_t)));
        }
    } else {
        RegDeleteValueW(key, L"ZhunCrosshair");
    }
    RegCloseKey(key);
    autostart_refresh();
}

/* ---------------- PNG 文件选择（动态加载 comdlg32.dll） ---------------- */
static int pick_png_file(HWND owner, wchar_t *outPath, DWORD outCount) {
    HMODULE dlg = LoadLibraryW(L"comdlg32.dll");
    if (!dlg) return 0;
    FARPROC raw = GetProcAddress(dlg, "GetOpenFileNameW");
    int ok = 0;
    if (raw) {
        BOOL (WINAPI *openFn)(LPOPENFILENAMEW) = NULL;
        memcpy(&openFn, &raw, sizeof(openFn));
        wchar_t buf[MAX_PATH];
        buf[0] = L'\0';
        OPENFILENAMEW ofn;
        memset(&ofn, 0, sizeof(ofn));
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = owner;
        ofn.lpstrFilter = L"PNG 图片 (*.png)\0*.png\0所有图片 (*.png;*.bmp;*.ico)\0*.png;*.bmp;*.ico\0\0";
        ofn.lpstrFile = buf;
        ofn.nMaxFile = MAX_PATH;
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
        ofn.lpstrTitle = L"选择准星图片（推荐透明背景 PNG）";
        if (openFn(&ofn)) {
            copy_wstr(outPath, outCount, buf);
            ok = 1;
        }
    }
    FreeLibrary(dlg);
    return ok;
}

/* ---------------- 预设编辑弹窗（纯 C 原生） ---------------- */
#define EDIT_ID_NAME 301
#define EDIT_ID_EXE  302
#define EDIT_ID_GRAB 303
#define EDIT_ID_CLR  304
#define EDIT_ID_OK   IDOK
#define EDIT_ID_CAN  IDCANCEL

static HWND g_editName, g_editExe;

static LRESULT CALLBACK edit_dlg_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case EDIT_ID_GRAB:
            if (g_lastFgExe[0]) SetWindowTextW(g_editExe, g_lastFgExe);
            else MessageBoxW(hwnd, L"请先切换一次目标游戏窗口，再打开此处绑定。", L"提示", MB_OK | MB_ICONINFORMATION);
            return 0;
        case EDIT_ID_CLR:
            SetWindowTextW(g_editExe, L"");
            return 0;
        case EDIT_ID_OK:
            if (g_editPresetIdx >= 0 && g_editPresetIdx < PRESET_N) {
                Preset *p = &g_cfg.presets[g_editPresetIdx];
                wchar_t nm[32], ex[64];
                GetWindowTextW(g_editName, nm, 32);
                GetWindowTextW(g_editExe, ex, 64);
                if (nm[0]) copy_wstr(p->name, 32, nm);
                copy_wstr(p->exe, 64, base_name(ex));
                config_save();
                if (g_settings) InvalidateRect(g_settings, NULL, FALSE);
            }
            DestroyWindow(hwnd);
            return 0;
        case EDIT_ID_CAN:
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g_editDlg = NULL;
        g_editName = NULL;
        g_editExe = NULL;
        if (g_settings) { EnableWindow(g_settings, TRUE); SetForegroundWindow(g_settings); }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void open_preset_edit_dialog(HWND owner, int idx) {
    if (g_editDlg || idx < 0 || idx >= PRESET_N) return;
    g_editPresetIdx = idx;
    const Preset *p = &g_cfg.presets[idx];

    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = edit_dlg_proc;
    wc.hInstance = g_inst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"ZhunPresetEdit";
    RegisterClassW(&wc);

    int dw = S(320), dh = S(200);
    RECT or; GetWindowRect(owner, &or);
    int x = (or.left + or.right - dw) / 2;
    int y = (or.top + or.bottom - dh) / 2;
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    RECT wr = {0, 0, dw, dh};
    AdjustWindowRectExForDpi(&wr, style, FALSE, 0, (UINT)(g_scale * 96.0f));
    g_editDlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"ZhunPresetEdit", L"编辑预设",
                                style, x, y, wr.right - wr.left, wr.bottom - wr.top,
                                owner, NULL, g_inst, NULL);
    if (!g_editDlg) return;
    apply_dwm_dark_titlebar(g_editDlg, T->dark);

    HFONT f = font_get(FONT_LABEL);
    HWND h1 = CreateWindowW(L"STATIC", L"预设名称：", WS_CHILD | WS_VISIBLE,
                            S(18), S(20), S(80), S(24), g_editDlg, NULL, g_inst, NULL);
    g_editName = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", p->name,
                                 WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP,
                                 S(96), S(17), S(204), S(26), g_editDlg, (HMENU)EDIT_ID_NAME, g_inst, NULL);
    HWND h2 = CreateWindowW(L"STATIC", L"绑定进程：", WS_CHILD | WS_VISIBLE,
                            S(18), S(60), S(80), S(24), g_editDlg, NULL, g_inst, NULL);
    g_editExe = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", p->exe,
                                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP,
                                S(96), S(57), S(204), S(26), g_editDlg, (HMENU)EDIT_ID_EXE, g_inst, NULL);
    HWND h3 = CreateWindowW(L"STATIC", L"例：cs2.exe（留空则不自动切换）", WS_CHILD | WS_VISIBLE,
                            S(96), S(87), S(206), S(20), g_editDlg, NULL, g_inst, NULL);
    HWND bGrab = CreateWindowW(L"BUTTON", L"取上次窗口", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                               S(18), S(114), S(100), S(28), g_editDlg, (HMENU)EDIT_ID_GRAB, g_inst, NULL);
    HWND bClr = CreateWindowW(L"BUTTON", L"清除绑定", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                              S(126), S(114), S(88), S(28), g_editDlg, (HMENU)EDIT_ID_CLR, g_inst, NULL);
    HWND bOk = CreateWindowW(L"BUTTON", L"保存", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON | WS_TABSTOP,
                             S(142), S(156), S(74), S(28), g_editDlg, (HMENU)EDIT_ID_OK, g_inst, NULL);
    HWND bCan = CreateWindowW(L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                              S(226), S(156), S(74), S(28), g_editDlg, (HMENU)EDIT_ID_CAN, g_inst, NULL);

    HWND ctrls[] = {h1, g_editName, h2, g_editExe, h3, bGrab, bClr, bOk, bCan};
    for (size_t i = 0; i < sizeof(ctrls) / sizeof(ctrls[0]); i++) {
        if (ctrls[i] && f) SendMessageW(ctrls[i], WM_SETFONT, (WPARAM)f, TRUE);
    }
    EnableWindow(owner, FALSE);
    ShowWindow(g_editDlg, SW_SHOW);
    SetFocus(g_editName);
}

/* ---------------- 设置界面布局（4 标签极简风） ---------------- */
#define SETTINGS_CW 420.0f
#define SETTINGS_CH 648.0f

typedef struct {
    RECT themeBtn;
    RECT tabBar;
    RECT tab[TAB_COUNT];
    RECT resetBtn;
    /* Tab 0: 准星 */
    RECT preview, monitorPill;
    RECT styleCard, styleCell[STYLE_N];
    RECT sliderCard, slider[4];
    RECT colorCard, swatch[PALETTE_N], toggle[4];
    RECT pngBtn, pngClearBtn;
    /* Tab 1: 帧率 */
    RECT fpsHero, fpsAction;
    RECT fpsOptCard, fpsToggle, fpsUnlockToggle, fpsCornerSeg;
    RECT fpsContentCard, fpsFlag[3];
    RECT fpsSliderCard, fpsSlider[2];
    /* Tab 2: 预设 */
    RECT sysCard, sysAutoToggle, sysTopToggle, sysStartToggle, sysThemeSeg;
    RECT presetCard[PRESET_N], presetUse[PRESET_N], presetBind[PRESET_N], presetEdit[PRESET_N];
    /* Tab 3: 热键 */
    RECT hkResetBtn;
    RECT hkCard, hkPill[HK_COUNT];
    RECT nudgeCard, nudgeSeg;
} Layout;

static Layout layout_calc(int cw) {
    Layout L;
    memset(&L, 0, sizeof(L));
    int pad = S(22), w = cw - pad * 2;

    L.themeBtn = (RECT){cw - pad - S(72), S(16), cw - pad, S(42)};
    L.tabBar = (RECT){pad, S(60), pad + w, S(92)};
    for (int i = 0; i < TAB_COUNT; i++) {
        L.tab[i] = (RECT){L.tabBar.left + (i * w) / TAB_COUNT, L.tabBar.top,
                          L.tabBar.left + ((i + 1) * w) / TAB_COUNT, L.tabBar.bottom};
    }
    L.resetBtn = (RECT){cw - pad - S(68), S(616), cw - pad, S(640)};

    /* Tab 0: 准星 */
    int y = S(100);
    L.preview = (RECT){pad, y, pad + w, y + S(102)};
    L.monitorPill = (RECT){L.preview.right - S(102), L.preview.bottom - S(32),
                           L.preview.right - S(10), L.preview.bottom - S(10)};
    y += S(102 + 8);
    L.styleCard = (RECT){pad, y, pad + w, y + S(104)};
    int gw = w - S(24), gx0 = pad + S(12), gy0 = y + S(26);
    for (int i = 0; i < STYLE_N; i++) {
        int col = i % 4, row = i / 4;
        int x0 = gx0 + (col * gw) / 4;
        int x1 = gx0 + ((col + 1) * gw) / 4;
        L.styleCell[i] = (RECT){x0, gy0 + row * S(37), x1, gy0 + (row + 1) * S(37)};
    }
    y += S(104 + 8);
    L.sliderCard = (RECT){pad, y, pad + w, y + S(134)};
    for (int i = 0; i < 4; i++) {
        int ry = y + S(7 + i * 30);
        L.slider[i] = (RECT){pad + S(82), ry, pad + w - S(62), ry + S(24)};
    }
    y += S(134 + 8);
    L.colorCard = (RECT){pad, y, pad + w, y + S(146)};
    int swSpan = (PALETTE_N - 1) * S(42);
    int swStart = pad + (w - swSpan) / 2;
    for (int i = 0; i < PALETTE_N; i++) {
        int cx = swStart + i * S(42);
        L.swatch[i] = (RECT){cx - S(13), y + S(9), cx + S(13), y + S(35)};
    }
    for (int i = 0; i < 4; i++) {
        int col = i % 2, row = i / 2;
        int x = pad + S(14 + col * 182);
        int ty = y + S(46 + row * 31);
        L.toggle[i] = (RECT){x, ty, x + S(166), ty + S(28)};
    }
    L.pngBtn = (RECT){pad + S(14), y + S(114), pad + S(98), y + S(138)};
    L.pngClearBtn = (RECT){pad + w - S(56), y + S(114), pad + w - S(14), y + S(138)};

    /* Tab 1: 帧率 */
    y = S(100);
    L.fpsHero = (RECT){pad, y, pad + w, y + S(90)};
    L.fpsAction = (RECT){pad + w - S(150), y + S(28), pad + w - S(16), y + S(62)};
    y += S(90 + 8);
    L.fpsOptCard = (RECT){pad, y, pad + w, y + S(118)};
    L.fpsToggle = (RECT){pad + S(14), y + S(10), pad + S(178), y + S(38)};
    L.fpsUnlockToggle = (RECT){pad + S(196), y + S(10), pad + w - S(14), y + S(38)};
    L.fpsCornerSeg = (RECT){pad + S(78), y + S(72), pad + w - S(14), y + S(102)};
    y += S(118 + 8);
    L.fpsContentCard = (RECT){pad, y, pad + w, y + S(106)};
    for (int i = 0; i < 3; i++) {
        int ry = y + S(8 + i * 32);
        L.fpsFlag[i] = (RECT){pad + S(14), ry, pad + w - S(14), ry + S(28)};
    }
    y += S(106 + 8);
    L.fpsSliderCard = (RECT){pad, y, pad + w, y + S(78)};
    for (int i = 0; i < 2; i++) {
        int ry = y + S(10 + i * 32);
        L.fpsSlider[i] = (RECT){pad + S(96), ry, pad + w - S(58), ry + S(26)};
    }

    /* Tab 2: 预设 */
    y = S(100);
    L.sysCard = (RECT){pad, y, pad + w, y + S(116)};
    L.sysAutoToggle = (RECT){pad + S(14), y + S(8), pad + S(178), y + S(36)};
    L.sysTopToggle = (RECT){pad + S(196), y + S(8), pad + w - S(14), y + S(36)};
    L.sysStartToggle = (RECT){pad + S(14), y + S(42), pad + S(178), y + S(70)};
    L.sysThemeSeg = (RECT){pad + S(84), y + S(78), pad + w - S(14), y + S(104)};
    y += S(116 + 10);
    for (int i = 0; i < PRESET_N; i++) {
        int cy = y + i * S(88);
        L.presetCard[i] = (RECT){pad, cy, pad + w, cy + S(80)};
        L.presetUse[i] = (RECT){pad + S(12), cy + S(12), pad + S(190), cy + S(68)};
        L.presetBind[i] = (RECT){pad + w - S(130), cy + S(26), pad + w - S(68), cy + S(54)};
        L.presetEdit[i] = (RECT){pad + w - S(60), cy + S(26), pad + w - S(14), cy + S(54)};
    }

    /* Tab 3: 热键 */
    L.hkResetBtn = (RECT){pad + w - S(82), S(104), pad + w, S(130)};
    L.hkCard = (RECT){pad, S(138), pad + w, S(536)};
    for (int i = 0; i < HK_COUNT; i++) {
        int ry = S(146 + i * 43);
        L.hkPill[i] = (RECT){pad + S(138), ry + S(3), pad + w - S(58), ry + S(33)};
    }
    L.nudgeCard = (RECT){pad, S(546), pad + w, S(604)};
    L.nudgeSeg = (RECT){pad + S(138), S(560), pad + w - S(14), S(590)};
    return L;
}

static void draw_switch(GpGraphics *g, RECT r, int on) {
    int swH = S(24), swW = S(42);
    int top = r.top + (r.bottom - r.top - swH) / 2;
    RECT sw = {r.right - swW, top, r.right, top + swH};
    fill_round(g, sw, Sf(12.0f), on ? T->green : T->track);
    float kx = on ? (float)sw.right - Sf(12.0f) : (float)sw.left + Sf(12.0f);
    fill_circle(g, kx, (sw.top + sw.bottom) / 2.0f, Sf(9.5f), 0xFFFFFFFF);
}

static void draw_mini_btn(GpGraphics *g, HDC dc, RECT r, const wchar_t *text, int accent) {
    fill_round(g, r, Sf(7.0f), accent ? argb_alpha(T->accent, 18) : T->segBg);
    draw_text_cached(dc, text, r, FONT_SMALL, accent ? T->accent : T->text, DT_CENTER);
}

static void draw_seg_bar(GpGraphics *g, HDC dc, RECT r, const wchar_t **labels, int n, int active) {
    fill_round(g, r, Sf(8.0f), T->segBg);
    int totalW = r.right - r.left;
    for (int i = 0; i < n; i++) {
        RECT cell = {r.left + (i * totalW) / n, r.top, r.left + ((i + 1) * totalW) / n, r.bottom};
        if (i == active) {
            RECT pill = {cell.left + S(2), cell.top + S(2), cell.right - S(2), cell.bottom - S(2)};
            fill_round(g, pill, Sf(6.0f), T->card);
        }
        draw_text_cached(dc, labels[i], cell, i == active ? FONT_SEG_BOLD : FONT_SEG,
                         i == active ? T->text : T->sub, DT_CENTER);
    }
}

static void draw_slider_row(GpGraphics *g, HDC dc, RECT tr, int labelX, int valRight,
                            const wchar_t *label, int val, int lo, int hi, const wchar_t *valText) {
    draw_text_cached(dc, label, (RECT){labelX, tr.top, tr.left - S(4), tr.bottom},
                     FONT_LABEL, T->text, DT_LEFT);
    float ty = (tr.top + tr.bottom) / 2.0f;
    float frac = hi > lo ? (float)(val - lo) / (float)(hi - lo) : 0.0f;
    float knobX = (float)tr.left + frac * (float)(tr.right - tr.left);
    float th = Sf(4.0f);
    fill_round_f(g, (float)tr.left, ty - th * 0.5f, (float)(tr.right - tr.left), th, th * 0.5f, T->track);
    if (knobX > (float)tr.left + 0.5f) {
        fill_round_f(g, (float)tr.left, ty - th * 0.5f, knobX - (float)tr.left, th, th * 0.5f, T->accent);
    }
    fill_circle(g, knobX, ty, Sf(8.5f), 0xFFFFFFFF);
    stroke_circle(g, knobX, ty, Sf(8.5f), 1.0f, 0x22000000);
    draw_text_cached(dc, valText, (RECT){tr.right + S(6), tr.top, valRight, tr.bottom},
                     FONT_LABEL, T->sub, DT_RIGHT);
}

static void draw_card(GpGraphics *g, RECT r) {
    fill_round(g, r, Sf(14.0f), T->card);
    if (T->dark) stroke_round(g, r, Sf(14.0f), 1.0f, T->cardBorder);
}

static const wchar_t *sliderLabels[4] = {L"大小", L"线宽", L"间隙", L"透明度"};
static const int sliderMin[4] = {8, 1, 0, 10};
static const int sliderMax[4] = {80, 8, 30, 100};

static int slider_get(int i) {
    Preset *p = cur_preset();
    switch (i) {
    case 0: return p->size;
    case 1: return p->thickness;
    case 2: return p->gap;
    default: return p->opacity;
    }
}

static void slider_set(int i, int v) {
    Preset *p = cur_preset();
    v = clampi(v, sliderMin[i], sliderMax[i]);
    switch (i) {
    case 0: p->size = v; break;
    case 1: p->thickness = v; break;
    case 2: p->gap = v; break;
    default: p->opacity = v; break;
    }
}

static void settings_paint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT client;
    GetClientRect(hwnd, &client);
    int cw = client.right, ch = client.bottom;
    if (cw <= 0 || ch <= 0) { EndPaint(hwnd, &ps); return; }

    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = mem ? CreateCompatibleBitmap(dc, cw, ch) : NULL;
    if (!mem || !bmp) {
        if (bmp) DeleteObject(bmp);
        if (mem) DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return;
    }
    HGDIOBJ oldBmp = SelectObject(mem, bmp);
    GpGraphics *g = NULL;
    if (GdipCreateFromHDC(mem, &g) != Ok || !g) {
        SelectObject(mem, oldBmp);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return;
    }
    GdipSetSmoothingMode(g, SmoothingModeAntiAlias);
    fill_round_f(g, 0.0f, 0.0f, (float)cw, (float)ch, 0.0f, T->bg);

    Layout L = layout_calc(cw);
    int pad = S(22), w = cw - pad * 2;
    Preset *p = cur_preset();

    /* 头部 */
    RECT mark = {pad, S(12), pad + S(38), S(50)};
    fill_round(g, mark, Sf(10.0f), 0xFF101012);
    float mcx = (mark.left + mark.right) / 2.0f, mcy = (mark.top + mark.bottom) / 2.0f;
    stroke_circle(g, mcx, mcy, Sf(9.0f), Sf(1.9f), 0xFFFFFFFF);
    GpPen *tick = NULL;
    if (GdipCreatePen1(0xFFFFFFFF, Sf(1.9f), UnitPixel, &tick) == Ok && tick) {
        GdipSetPenStartCap(tick, LineCapRound);
        GdipSetPenEndCap(tick, LineCapRound);
        GdipDrawLine(g, tick, mcx, mcy - Sf(13.8f), mcx, mcy - Sf(10.8f));
        GdipDrawLine(g, tick, mcx, mcy + Sf(10.8f), mcx, mcy + Sf(13.8f));
        GdipDrawLine(g, tick, mcx - Sf(13.8f), mcy, mcx - Sf(10.8f), mcy);
        GdipDrawLine(g, tick, mcx + Sf(10.8f), mcy, mcx + Sf(13.8f), mcy);
        GdipDeletePen(tick);
    }
    fill_circle(g, mcx, mcy, Sf(2.1f), 0xFFFFFFFF);
    draw_text_cached(mem, L"准星工具", (RECT){pad + S(49), S(9), pad + S(200), S(36)}, FONT_TITLE, T->text, DT_LEFT);
    draw_text_cached(mem, L"极简屏幕叠加 · " APP_VERSION, (RECT){pad + S(49), S(34), pad + S(260), S(52)}, FONT_SMALL, T->sub, DT_LEFT);
    draw_mini_btn(g, mem, L.themeBtn, g_cfg.theme == 0 ? L"自动主题" : (g_cfg.theme == 1 ? L"浅色主题" : L"深色主题"), 0);

    /* 标签栏 */
    draw_seg_bar(g, mem, L.tabBar, tabNames, TAB_COUNT, g_activeTab);

    if (g_activeTab == 0) {
        /* 预览卡 */
        fill_round(g, L.preview, Sf(15.0f), T->preview);
        float pcx = (L.preview.left + L.preview.right) / 2.0f;
        float pcy = (L.preview.top + L.preview.bottom) / 2.0f;
        GpImage *png = png_cache_get(p);
        float pr = p->size > 38 ? 38.0f : (float)p->size;
        if (png) {
            draw_custom_png(g, png, pcx, pcy, Sf(pr), p->opacity);
        } else {
            float pgap = p->size > 38 ? (float)p->gap * (38.0f / (float)p->size) : (float)p->gap;
            draw_crosshair(g, pcx, pcy, Sf(pr), Sf((float)p->thickness),
                           argb_alpha(palette[p->color], p->opacity),
                           p->style, Sf(pgap), p->centerDot, p->outline);
        }
        /* 左上角预设名胶囊 */
        RECT pTag = {L.preview.left + S(10), L.preview.top + S(10), L.preview.left + S(78), L.preview.top + S(30)};
        fill_round(g, pTag, Sf(8.0f), 0x28FFFFFF);
        draw_text_cached(mem, p->name, pTag, FONT_SMALL, 0xFFE5E5EA, DT_CENTER);
        /* 预览 FPS 位置小徽标 */
        if (g_cfg.showFps) {
            int pw = S(46), ph = S(18), pm = S(10);
            int c = g_cfg.fpsCorner == 4 ? 0 : g_cfg.fpsCorner;
            int fx = (c == 0 || c == 2) ? L.preview.left + pm : L.preview.right - pw - pm;
            int fy = (c == 0 || c == 1) ? L.preview.top + pm : L.preview.bottom - ph - pm;
            if (c == 0) fx = pTag.right + S(6);
            if (c == 3) fx = L.monitorPill.left - pw - S(6);
            RECT fp = {fx, fy, fx + pw, fy + ph};
            fill_round(g, fp, Sf(6.0f), 0x30FFFFFF);
            DWORD dc2 = g_fps.state == FPS_STATE_NO_PERM ? T->amber
                      : (g_fps.fps >= 60.0 ? T->green : (g_fps.fps >= 30.0 ? T->amber : (g_fps.fps > 0.5 ? T->red : T->sub)));
            fill_circle(g, (float)fp.left + Sf(8.0f), (fp.top + fp.bottom) / 2.0f, Sf(2.5f), dc2);
            draw_text_cached(mem, L"FPS", (RECT){fp.left + S(12), fp.top, fp.right - S(4), fp.bottom},
                             FONT_SMALL, 0xFFE5E5EA, DT_CENTER);
        }
        fill_round(g, L.monitorPill, Sf(11.0f), 0x33FFFFFF);
        wchar_t monText[32];
        swprintf(monText, 32, L"显示器 %d/%d", g_cfg.monitor + 1, g_monitorCount);
        draw_text_cached(mem, monText, L.monitorPill, FONT_SMALL, 0xFFFFFFFF, DT_CENTER);

        /* 样式卡（4x2 = 8 种） */
        draw_card(g, L.styleCard);
        draw_text_cached(mem, L"样式", (RECT){pad + S(14), L.styleCard.top + S(5), pad + S(90), L.styleCard.top + S(24)},
                         FONT_LABEL_BOLD, T->text, DT_LEFT);
        if (p->useCustomPng) {
            draw_text_cached(mem, L"当前使用自定义图片", (RECT){pad + S(90), L.styleCard.top + S(5), pad + w - S(14), L.styleCard.top + S(24)},
                             FONT_SMALL, T->accent, DT_RIGHT);
        }
        for (int i = 0; i < STYLE_N; i++) {
            RECT cell = L.styleCell[i];
            int active = (!p->useCustomPng && i == p->style);
            if (active) {
                RECT pill = {cell.left + S(3), cell.top + S(2), cell.right - S(3), cell.bottom - S(2)};
                fill_round(g, pill, Sf(8.0f), T->segBg);
            }
            float gx = (cell.left + cell.right) / 2.0f;
            draw_crosshair(g, gx, (float)cell.top + Sf(12.5f), Sf(8.0f), Sf(1.5f),
                           active ? T->accent : T->text, i, Sf(2.5f), 1, 0);
            draw_text_cached(mem, styleNames[i], (RECT){cell.left, cell.bottom - S(15), cell.right, cell.bottom - S(1)},
                             active ? FONT_SEG_BOLD : FONT_SEG, active ? T->accent : T->sub, DT_CENTER);
        }

        /* 滑杆卡 */
        draw_card(g, L.sliderCard);
        for (int i = 0; i < 4; i++) {
            wchar_t val[16];
            if (i == 3) swprintf(val, 16, L"%d%%", slider_get(i));
            else swprintf(val, 16, L"%d", slider_get(i));
            draw_slider_row(g, mem, L.slider[i], pad + S(14), cw - pad - S(12),
                            sliderLabels[i], slider_get(i), sliderMin[i], sliderMax[i], val);
            if (i < 3) {
                fill_round_f(g, (float)(pad + S(14)), (float)(L.slider[i].bottom + S(3)),
                             (float)(w - S(28)), 1.0f, 0.0f, T->sep);
            }
        }

        /* 颜色 + 开关 + PNG 卡 */
        draw_card(g, L.colorCard);
        for (int i = 0; i < PALETTE_N; i++) {
            float cx = (L.swatch[i].left + L.swatch[i].right) / 2.0f;
            float cy = (L.swatch[i].top + L.swatch[i].bottom) / 2.0f;
            if (i == p->color && !p->useCustomPng) stroke_circle(g, cx, cy, Sf(14.5f), Sf(2.0f), T->accent);
            fill_circle(g, cx, cy, Sf(11.0f), palette[i]);
            if (i == 0 || i == 1) stroke_circle(g, cx, cy, Sf(11.0f), 1.0f, T->sep);
        }
        fill_round_f(g, (float)(pad + S(14)), (float)(L.colorCard.top + S(41)), (float)(w - S(28)), 1.0f, 0.0f, T->sep);
        const wchar_t *tLabels[4] = {L"中心点", L"黑色描边", L"开镜隐藏", L"开火扩散"};
        int tVals[4] = {p->centerDot, p->outline, p->hideOnAds, p->fireBloom};
        for (int i = 0; i < 4; i++) {
            RECT r = L.toggle[i];
            draw_text_cached(mem, tLabels[i], (RECT){r.left, r.top, r.right - S(48), r.bottom},
                             FONT_LABEL, T->text, DT_LEFT);
            draw_switch(g, r, tVals[i]);
        }
        fill_round_f(g, (float)(pad + S(14)), (float)(L.colorCard.top + S(109)), (float)(w - S(28)), 1.0f, 0.0f, T->sep);
        draw_mini_btn(g, mem, L.pngBtn, L"导入图片", 1);
        wchar_t pngInfo[MAX_PATH];
        if (p->useCustomPng && p->pngPath[0]) {
            swprintf(pngInfo, MAX_PATH, g_pngFailed ? L"读取失败: %ls" : L"%ls", base_name(p->pngPath));
        } else {
            copy_wstr(pngInfo, MAX_PATH, L"支持透明 PNG / BMP / ICO");
        }
        RECT infoR = {L.pngBtn.right + S(8), L.pngBtn.top, L.pngClearBtn.left - S(8), L.pngBtn.bottom};
        draw_text_cached(mem, pngInfo, infoR, FONT_SMALL, g_pngFailed ? T->red : T->sub, DT_LEFT);
        if (p->useCustomPng) draw_mini_btn(g, mem, L.pngClearBtn, L"清除", 0);
    }
    else if (g_activeTab == 1) {
        /* Tab 1: 帧率 */
        draw_card(g, L.fpsHero);
        wchar_t hero[32], sub[96];
        DWORD hc = T->sub;
        if (!g_cfg.showFps) {
            copy_wstr(hero, 32, L"已关闭");
            copy_wstr(sub, 96, L"零后台线程 · 零性能开销");
        } else if (g_fps.state == FPS_STATE_NO_PERM) {
            copy_wstr(hero, 32, L"需权限");
            hc = T->amber;
            if (g_fps.refreshHz > 0) swprintf(sub, 96, L"显示器 %lu Hz · 需管理员或性能日志组", (unsigned long)g_fps.refreshHz);
            else copy_wstr(sub, 96, L"ETW 实时帧率需管理员或性能日志组");
        } else if (g_fps.state == FPS_STATE_ERROR) {
            copy_wstr(hero, 32, L"启动失败");
            hc = T->red;
            swprintf(sub, 96, L"错误码 #%lu", (unsigned long)g_fps.lastErr);
        } else if (g_fps.fps > 0.5) {
            swprintf(hero, 32, L"%d FPS", (int)(g_fps.fps + 0.5));
            hc = g_fps.fps >= 60.0 ? T->green : (g_fps.fps >= 30.0 ? T->amber : T->red);
            if (g_fps.low1Fps > 0.5) swprintf(sub, 96, L"帧时间 %.1f ms · 1%%低 %d FPS", g_fps.frameMs, (int)(g_fps.low1Fps + 0.5));
            else swprintf(sub, 96, L"帧时间 %.1f ms", g_fps.frameMs);
        } else {
            copy_wstr(hero, 32, L"-- FPS");
            if (g_fps.refreshHz > 0) swprintf(sub, 96, L"等待前台 DXGI/D3D9 渲染（%lu Hz）", (unsigned long)g_fps.refreshHz);
            else copy_wstr(sub, 96, L"等待前台 DXGI/D3D9 渲染");
        }
        draw_text_cached(mem, hero, (RECT){pad + S(18), L.fpsHero.top + S(14), pad + S(210), L.fpsHero.top + S(52)},
                         FONT_HERO, hc, DT_LEFT);
        draw_text_cached(mem, sub, (RECT){pad + S(18), L.fpsHero.top + S(56), pad + w - S(16), L.fpsHero.bottom - S(10)},
                         FONT_SMALL, T->sub, DT_LEFT);
        if (g_cfg.showFps && g_fps.state == FPS_STATE_NO_PERM) {
            draw_mini_btn(g, mem, L.fpsAction, L"以管理员重启测帧率", 1);
        }

        draw_card(g, L.fpsOptCard);
        draw_text_cached(mem, L"实时帧率 HUD", (RECT){L.fpsToggle.left, L.fpsToggle.top, L.fpsToggle.right - S(48), L.fpsToggle.bottom},
                         FONT_LABEL, T->text, DT_LEFT);
        draw_switch(g, L.fpsToggle, g_cfg.showFps);
        draw_text_cached(mem, L"解锁拖拽位置", (RECT){L.fpsUnlockToggle.left, L.fpsUnlockToggle.top, L.fpsUnlockToggle.right - S(48), L.fpsUnlockToggle.bottom},
                         FONT_LABEL, g_cfg.showFps ? T->text : T->sub, DT_LEFT);
        draw_switch(g, L.fpsUnlockToggle, g_fpsUnlocked);
        fill_round_f(g, (float)(pad + S(14)), (float)(L.fpsOptCard.top + S(52)), (float)(w - S(28)), 1.0f, 0.0f, T->sep);
        draw_text_cached(mem, L"HUD 位置", (RECT){pad + S(14), L.fpsCornerSeg.top, pad + S(74), L.fpsCornerSeg.bottom},
                         FONT_LABEL, T->text, DT_LEFT);
        draw_seg_bar(g, mem, L.fpsCornerSeg, cornerNames, CORNER_N, g_cfg.fpsCorner);

        draw_card(g, L.fpsContentCard);
        const wchar_t *flagNames[3] = {L"显示帧生成时间 (ms)", L"显示 1% Low 帧率", L"显示迷你帧时间曲线"};
        int flagVals[3] = {g_cfg.fpsShowMs, g_cfg.fpsShowLow1, g_cfg.fpsShowGraph};
        for (int i = 0; i < 3; i++) {
            RECT r = L.fpsFlag[i];
            draw_text_cached(mem, flagNames[i], (RECT){r.left, r.top, r.right - S(50), r.bottom},
                             FONT_LABEL, T->text, DT_LEFT);
            draw_switch(g, r, flagVals[i]);
            if (i < 2) fill_round_f(g, (float)(pad + S(14)), (float)(r.bottom + S(2)), (float)(w - S(28)), 1.0f, 0.0f, T->sep);
        }

        draw_card(g, L.fpsSliderCard);
        wchar_t opTxt[16], scTxt[16];
        swprintf(opTxt, 16, L"%d%%", g_cfg.fpsOpacity);
        swprintf(scTxt, 16, L"%d%%", g_cfg.fpsScale);
        draw_slider_row(g, mem, L.fpsSlider[0], pad + S(14), cw - pad - S(12),
                        L"背景不透明度", g_cfg.fpsOpacity, 30, 100, opTxt);
        fill_round_f(g, (float)(pad + S(14)), (float)(L.fpsSlider[0].bottom + S(3)), (float)(w - S(28)), 1.0f, 0.0f, T->sep);
        draw_slider_row(g, mem, L.fpsSlider[1], pad + S(14), cw - pad - S(12),
                        L"HUD 缩放", g_cfg.fpsScale, 80, 150, scTxt);

        RECT tipCard = {pad, L.fpsSliderCard.bottom + S(10), pad + w, S(606)};
        draw_card(g, tipCard);
        draw_text_cached(mem, L"原理：Windows ETW（DXGI / D3D9），零注入、不读内存。",
                         (RECT){pad + S(14), tipCard.top + S(6), pad + w - S(14), tipCard.top + S(30)},
                         FONT_SMALL, T->sub, DT_LEFT);
        draw_text_cached(mem, L"免提权技巧：将用户加入「Performance Log Users」组并重登即可。",
                         (RECT){pad + S(14), tipCard.top + S(30), pad + w - S(14), tipCard.bottom - S(6)},
                         FONT_SMALL, T->sub, DT_LEFT);
    }
    else if (g_activeTab == 2) {
        /* Tab 2: 预设与通用 */
        draw_card(g, L.sysCard);
        draw_text_cached(mem, L"自动切换预设", (RECT){L.sysAutoToggle.left, L.sysAutoToggle.top, L.sysAutoToggle.right - S(48), L.sysAutoToggle.bottom},
                         FONT_LABEL, T->text, DT_LEFT);
        draw_switch(g, L.sysAutoToggle, g_cfg.autoPreset);
        draw_text_cached(mem, L"置顶守护", (RECT){L.sysTopToggle.left, L.sysTopToggle.top, L.sysTopToggle.right - S(48), L.sysTopToggle.bottom},
                         FONT_LABEL, T->text, DT_LEFT);
        draw_switch(g, L.sysTopToggle, g_cfg.keepTopmost);
        draw_text_cached(mem, L"开机自启", (RECT){L.sysStartToggle.left, L.sysStartToggle.top, L.sysStartToggle.right - S(48), L.sysStartToggle.bottom},
                         FONT_LABEL, T->text, DT_LEFT);
        draw_switch(g, L.sysStartToggle, g_autostart);
        fill_round_f(g, (float)(pad + S(14)), (float)(L.sysCard.top + S(73)), (float)(w - S(28)), 1.0f, 0.0f, T->sep);
        draw_text_cached(mem, L"外观主题", (RECT){pad + S(14), L.sysThemeSeg.top, pad + S(78), L.sysThemeSeg.bottom},
                         FONT_LABEL, T->text, DT_LEFT);
        draw_seg_bar(g, mem, L.sysThemeSeg, themeNames, 3, g_cfg.theme);

        for (int i = 0; i < PRESET_N; i++) {
            const Preset *pr = &g_cfg.presets[i];
            int active = (i == g_cfg.activePreset);
            draw_card(g, L.presetCard[i]);
            if (active) stroke_round(g, L.presetCard[i], Sf(14.0f), Sf(1.8f), T->accent);

            RECT miniBox = {L.presetCard[i].left + S(14), L.presetCard[i].top + S(16),
                            L.presetCard[i].left + S(62), L.presetCard[i].top + S(64)};
            fill_round(g, miniBox, Sf(10.0f), T->preview);
            draw_crosshair(g, (miniBox.left + miniBox.right) / 2.0f, (miniBox.top + miniBox.bottom) / 2.0f,
                           Sf(13.0f), Sf(1.7f), palette[pr->color], pr->style, Sf(3.0f), pr->centerDot, pr->outline);

            wchar_t titleBuf[48];
            swprintf(titleBuf, 48, active ? L"%ls（当前）" : L"%ls", pr->name);
            draw_text_cached(mem, titleBuf, (RECT){miniBox.right + S(12), L.presetCard[i].top + S(16),
                                                   L.presetBind[i].left - S(6), L.presetCard[i].top + S(42)},
                             FONT_LABEL_BOLD, active ? T->accent : T->text, DT_LEFT);
            wchar_t exeBuf[80];
            if (pr->exe[0]) swprintf(exeBuf, 80, L"绑定：%ls", pr->exe);
            else copy_wstr(exeBuf, 80, L"未绑定游戏进程");
            draw_text_cached(mem, exeBuf, (RECT){miniBox.right + S(12), L.presetCard[i].top + S(42),
                                                 L.presetBind[i].left - S(6), L.presetCard[i].top + S(64)},
                             FONT_SMALL, T->sub, DT_LEFT);
            draw_mini_btn(g, mem, L.presetBind[i], L"绑当前", 0);
            draw_mini_btn(g, mem, L.presetEdit[i], L"编辑", 0);
        }
        draw_text_cached(mem, L"提示：先切到目标游戏再点「绑当前」，仅读窗口进程名不读内存。",
                         (RECT){pad, S(586), pad + w, S(608)}, FONT_SMALL, T->sub, DT_LEFT);
    }
    else {
        /* Tab 3: 热键 */
        draw_text_cached(mem, L"点击热键框后按下新组合 · Esc 取消 · Delete 解绑",
                         (RECT){pad + S(2), S(104), L.hkResetBtn.left - S(6), S(130)},
                         FONT_SMALL, T->sub, DT_LEFT);
        draw_mini_btn(g, mem, L.hkResetBtn, L"恢复默认", 0);

        draw_card(g, L.hkCard);
        for (int i = 0; i < HK_COUNT; i++) {
            int ry = S(146 + i * 43);
            draw_text_cached(mem, hkActionNames[i], (RECT){pad + S(14), ry, pad + S(134), ry + S(36)},
                             FONT_LABEL, T->text, DT_LEFT);
            RECT pr = L.hkPill[i];
            if (g_recHotkey == i) {
                fill_round(g, pr, Sf(8.0f), argb_alpha(T->accent, 22));
                stroke_round(g, pr, Sf(8.0f), 1.4f, T->accent);
                draw_text_cached(mem, L"请按下新组合键...", pr, FONT_SMALL, T->accent, DT_CENTER);
            } else {
                fill_round(g, pr, Sf(8.0f), T->segBg);
                wchar_t hkTxt[64];
                format_hotkey(g_cfg.hotkeys[i], hkTxt, 64);
                draw_text_cached(mem, hkTxt, pr, FONT_SMALL, T->text, DT_CENTER);
            }
            RECT stR = {pr.right + S(6), ry, pad + w - S(12), ry + S(36)};
            const wchar_t *stTxt = g_hkOk[i] == 1 ? L"正常" : (g_hkOk[i] == 2 ? L"未设" : L"冲突");
            DWORD stCol = g_hkOk[i] == 1 ? T->green : (g_hkOk[i] == 2 ? T->sub : T->red);
            draw_text_cached(mem, stTxt, stR, FONT_SMALL, stCol, DT_RIGHT);
            if (i < HK_COUNT - 1) {
                fill_round_f(g, (float)(pad + S(14)), (float)(ry + S(40)), (float)(w - S(28)), 1.0f, 0.0f, T->sep);
            }
        }

        draw_card(g, L.nudgeCard);
        draw_text_cached(mem, L"方向键微调步长", (RECT){pad + S(14), L.nudgeCard.top + S(8), pad + S(134), L.nudgeCard.top + S(36)},
                         FONT_LABEL, T->text, DT_LEFT);
        draw_text_cached(mem, L"连按两次自动加速 ×5", (RECT){pad + S(14), L.nudgeCard.top + S(34), pad + S(136), L.nudgeCard.bottom - S(6)},
                         FONT_SMALL, T->sub, DT_LEFT);
        const wchar_t *nsLabels[3] = {L"1 px", L"5 px", L"10 px"};
        int nsIdx = g_cfg.nudgeStep == 10 ? 2 : (g_cfg.nudgeStep == 5 ? 1 : 0);
        draw_seg_bar(g, mem, L.nudgeSeg, nsLabels, 3, nsIdx);
    }

    /* 页脚 */
    RECT footerL = {pad, S(616), cw - pad - S(76), S(640)};
    int conflicts = hotkeys_conflict_count();
    if (g_saveFailed) {
        draw_text_cached(mem, L"配置写入失败（当前目录可能只读）", footerL, FONT_SMALL, T->amber, DT_LEFT);
    } else if (conflicts > 0) {
        wchar_t msg[64];
        swprintf(msg, 64, L"有 %d 个全局热键被占用，请在「热键」页修改", conflicts);
        draw_text_cached(mem, msg, footerL, FONT_SMALL, T->amber, DT_LEFT);
    } else {
        draw_text_cached(mem, L"无联网 · 无遥测 · 不注入游戏进程", footerL, FONT_SMALL, T->sub, DT_LEFT);
    }
    draw_text_cached(mem, L"恢复默认", L.resetBtn, FONT_SUB, T->accent, DT_RIGHT);

    GdipDeleteGraphics(g);
    BitBlt(dc, 0, 0, cw, ch, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

/* ---------------- 状态刷新 ---------------- */
static void apply_change(void) {
    overlay_update();
    fps_overlay_update();
    if (g_settings) InvalidateRect(g_settings, NULL, FALSE);
}

static void preset_switch(int idx, int save) {
    idx = clampi(idx, 0, PRESET_N - 1);
    g_cfg.activePreset = idx;
    g_bloomOffset = 0.0f;
    png_cache_free();
    if (save) config_save();
    timers_sync();
    overlay_update();
    if (g_settings) InvalidateRect(g_settings, NULL, FALSE);
}

static void slider_from_x(int kind, int x, const Layout *L) {
    if (kind >= 0 && kind < 4) {
        RECT tr = L->slider[kind];
        if (tr.right <= tr.left) return;
        float frac = (float)(x - tr.left) / (float)(tr.right - tr.left);
        if (frac < 0.0f) frac = 0.0f;
        if (frac > 1.0f) frac = 1.0f;
        slider_set(kind, sliderMin[kind] + (int)(frac * (sliderMax[kind] - sliderMin[kind]) + 0.5f));
        overlay_update();
    } else if (kind == 10 || kind == 11) {
        RECT tr = L->fpsSlider[kind - 10];
        if (tr.right <= tr.left) return;
        float frac = (float)(x - tr.left) / (float)(tr.right - tr.left);
        if (frac < 0.0f) frac = 0.0f;
        if (frac > 1.0f) frac = 1.0f;
        if (kind == 10) g_cfg.fpsOpacity = 30 + (int)(frac * 70.0f + 0.5f);
        else g_cfg.fpsScale = 80 + (int)(frac * 70.0f + 0.5f);
        fps_overlay_update();
    }
    if (g_settings) InvalidateRect(g_settings, NULL, FALSE);
}

static int hit_clickable(const Layout *L, int x, int y) {
    if (pt_in(L->themeBtn, x, y) || pt_in(L->tabBar, x, y) || pt_in(L->resetBtn, x, y)) return 1;
    if (g_activeTab == 0) {
        if (pt_in(L->monitorPill, x, y) || pt_in(L->pngBtn, x, y)) return 1;
        if (cur_preset()->useCustomPng && pt_in(L->pngClearBtn, x, y)) return 1;
        for (int i = 0; i < STYLE_N; i++) if (pt_in(L->styleCell[i], x, y)) return 1;
        for (int i = 0; i < 4; i++) {
            RECT h = L->slider[i];
            h.left -= S(10); h.right += S(10); h.top -= S(3); h.bottom += S(3);
            if (pt_in(h, x, y) || pt_in(L->toggle[i], x, y)) return 1;
        }
        for (int i = 0; i < PALETTE_N; i++) {
            RECT h = L->swatch[i];
            h.left -= S(5); h.right += S(5); h.top -= S(5); h.bottom += S(5);
            if (pt_in(h, x, y)) return 1;
        }
    } else if (g_activeTab == 1) {
        if (pt_in(L->fpsToggle, x, y) || pt_in(L->fpsUnlockToggle, x, y) || pt_in(L->fpsCornerSeg, x, y)) return 1;
        if (g_cfg.showFps && g_fps.state == FPS_STATE_NO_PERM && pt_in(L->fpsAction, x, y)) return 1;
        for (int i = 0; i < 3; i++) if (pt_in(L->fpsFlag[i], x, y)) return 1;
        for (int i = 0; i < 2; i++) {
            RECT h = L->fpsSlider[i];
            h.left -= S(10); h.right += S(10); h.top -= S(3); h.bottom += S(3);
            if (pt_in(h, x, y)) return 1;
        }
    } else if (g_activeTab == 2) {
        if (pt_in(L->sysAutoToggle, x, y) || pt_in(L->sysTopToggle, x, y) ||
            pt_in(L->sysStartToggle, x, y) || pt_in(L->sysThemeSeg, x, y)) return 1;
        for (int i = 0; i < PRESET_N; i++) {
            if (pt_in(L->presetUse[i], x, y) || pt_in(L->presetBind[i], x, y) || pt_in(L->presetEdit[i], x, y)) return 1;
        }
    } else {
        if (pt_in(L->hkResetBtn, x, y) || pt_in(L->nudgeSeg, x, y)) return 1;
        for (int i = 0; i < HK_COUNT; i++) if (pt_in(L->hkPill[i], x, y)) return 1;
    }
    return 0;
}

static void settings_click(HWND hwnd, int x, int y) {
    RECT client;
    GetClientRect(hwnd, &client);
    Layout L = layout_calc(client.right);

    /* 若正在录热键，点击其他区域即取消录制 */
    if (g_recHotkey >= 0) {
        g_recHotkey = -1;
        hotkeys_register_all();
    }

    if (pt_in(L.themeBtn, x, y)) {
        g_cfg.theme = (g_cfg.theme + 1) % 3;
        theme_refresh();
        config_save();
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    if (pt_in(L.tabBar, x, y)) {
        int tw = L.tabBar.right - L.tabBar.left;
        if (tw > 0) g_activeTab = clampi(((x - L.tabBar.left) * TAB_COUNT) / tw, 0, TAB_COUNT - 1);
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    if (pt_in(L.resetBtn, x, y)) {
        if (MessageBoxW(hwnd, L"确定将所有预设、帧率 HUD 与热键恢复为默认值？", L"恢复默认",
                        MB_OKCANCEL | MB_ICONQUESTION) == IDOK) {
            int mon = g_cfg.monitor;
            config_init_defaults();
            g_cfg.monitor = mon;
            png_cache_free();
            theme_refresh();
            hotkeys_register_all();
            fps_apply_state();
            config_save();
            apply_change();
        }
        return;
    }

    Preset *p = cur_preset();
    if (g_activeTab == 0) {
        if (pt_in(L.monitorPill, x, y)) {
            monitors_refresh();
            g_cfg.monitor = (g_cfg.monitor + 1) % g_monitorCount;
            p->dx = p->dy = 0;
            config_save();
            apply_change();
            return;
        }
        for (int i = 0; i < STYLE_N; i++) {
            if (pt_in(L.styleCell[i], x, y)) {
                p->style = i;
                p->useCustomPng = 0;
                config_save();
                apply_change();
                return;
            }
        }
        for (int i = 0; i < 4; i++) {
            RECT h = L.slider[i];
            h.left -= S(10); h.right += S(10); h.top -= S(3); h.bottom += S(3);
            if (pt_in(h, x, y)) {
                g_dragSlider = i;
                SetCapture(hwnd);
                slider_from_x(i, x, &L);
                return;
            }
        }
        for (int i = 0; i < PALETTE_N; i++) {
            RECT h = L.swatch[i];
            h.left -= S(5); h.right += S(5); h.top -= S(5); h.bottom += S(5);
            if (pt_in(h, x, y)) {
                p->color = i;
                p->useCustomPng = 0;
                config_save();
                apply_change();
                return;
            }
        }
        for (int i = 0; i < 4; i++) {
            if (pt_in(L.toggle[i], x, y)) {
                switch (i) {
                case 0: p->centerDot = !p->centerDot; break;
                case 1: p->outline = !p->outline; break;
                case 2: p->hideOnAds = !p->hideOnAds; break;
                default: p->fireBloom = !p->fireBloom; break;
                }
                timers_sync();
                config_save();
                apply_change();
                return;
            }
        }
        if (pt_in(L.pngBtn, x, y)) {
            wchar_t picked[MAX_PATH];
            if (pick_png_file(hwnd, picked, MAX_PATH)) {
                copy_wstr(p->pngPath, MAX_PATH, picked);
                p->useCustomPng = 1;
                png_cache_free();
                config_save();
                apply_change();
            }
            return;
        }
        if (p->useCustomPng && pt_in(L.pngClearBtn, x, y)) {
            p->useCustomPng = 0;
            png_cache_free();
            config_save();
            apply_change();
            return;
        }
    }
    else if (g_activeTab == 1) {
        if (pt_in(L.fpsToggle, x, y)) {
            g_cfg.showFps = !g_cfg.showFps;
            config_save();
            fps_apply_state();
            InvalidateRect(hwnd, NULL, FALSE);
            return;
        }
        if (g_cfg.showFps && pt_in(L.fpsUnlockToggle, x, y)) {
            g_fpsUnlocked = !g_fpsUnlocked;
            fps_overlay_apply_exstyle();
            fps_overlay_update();
            InvalidateRect(hwnd, NULL, FALSE);
            return;
        }
        if (g_cfg.showFps && g_fps.state == FPS_STATE_NO_PERM && pt_in(L.fpsAction, x, y)) {
            relaunch_as_admin();
            return;
        }
        if (pt_in(L.fpsCornerSeg, x, y)) {
            int cw2 = L.fpsCornerSeg.right - L.fpsCornerSeg.left;
            if (cw2 > 0) g_cfg.fpsCorner = clampi(((x - L.fpsCornerSeg.left) * CORNER_N) / cw2, 0, CORNER_N - 1);
            config_save();
            fps_overlay_update();
            InvalidateRect(hwnd, NULL, FALSE);
            return;
        }
        for (int i = 0; i < 3; i++) {
            if (pt_in(L.fpsFlag[i], x, y)) {
                if (i == 0) g_cfg.fpsShowMs = !g_cfg.fpsShowMs;
                else if (i == 1) g_cfg.fpsShowLow1 = !g_cfg.fpsShowLow1;
                else g_cfg.fpsShowGraph = !g_cfg.fpsShowGraph;
                config_save();
                fps_overlay_update();
                InvalidateRect(hwnd, NULL, FALSE);
                return;
            }
        }
        for (int i = 0; i < 2; i++) {
            RECT h = L.fpsSlider[i];
            h.left -= S(10); h.right += S(10); h.top -= S(3); h.bottom += S(3);
            if (pt_in(h, x, y)) {
                g_dragSlider = 10 + i;
                SetCapture(hwnd);
                slider_from_x(g_dragSlider, x, &L);
                return;
            }
        }
    }
    else if (g_activeTab == 2) {
        if (pt_in(L.sysAutoToggle, x, y)) {
            g_cfg.autoPreset = !g_cfg.autoPreset;
            config_save();
            InvalidateRect(hwnd, NULL, FALSE);
            return;
        }
        if (pt_in(L.sysTopToggle, x, y)) {
            g_cfg.keepTopmost = !g_cfg.keepTopmost;
            config_save();
            InvalidateRect(hwnd, NULL, FALSE);
            return;
        }
        if (pt_in(L.sysStartToggle, x, y)) {
            autostart_set(!g_autostart);
            InvalidateRect(hwnd, NULL, FALSE);
            return;
        }
        if (pt_in(L.sysThemeSeg, x, y)) {
            int tw = L.sysThemeSeg.right - L.sysThemeSeg.left;
            if (tw > 0) g_cfg.theme = clampi(((x - L.sysThemeSeg.left) * 3) / tw, 0, 2);
            theme_refresh();
            config_save();
            InvalidateRect(hwnd, NULL, FALSE);
            return;
        }
        for (int i = 0; i < PRESET_N; i++) {
            if (pt_in(L.presetBind[i], x, y)) {
                if (g_lastFgExe[0]) {
                    copy_wstr(g_cfg.presets[i].exe, 64, g_lastFgExe);
                    config_save();
                    InvalidateRect(hwnd, NULL, FALSE);
                } else {
                    MessageBoxW(hwnd, L"请先切到目标游戏窗口一次，再回来点击「绑当前」，或点「编辑」手动输入进程名。",
                                L"绑定进程", MB_OK | MB_ICONINFORMATION);
                }
                return;
            }
            if (pt_in(L.presetEdit[i], x, y)) {
                open_preset_edit_dialog(hwnd, i);
                return;
            }
            if (pt_in(L.presetUse[i], x, y)) {
                preset_switch(i, 1);
                return;
            }
        }
    }
    else {
        if (pt_in(L.hkResetBtn, x, y)) {
            for (int i = 0; i < HK_COUNT; i++) g_cfg.hotkeys[i] = DEFAULT_HOTKEYS[i];
            hotkeys_register_all();
            config_save();
            InvalidateRect(hwnd, NULL, FALSE);
            return;
        }
        if (pt_in(L.nudgeSeg, x, y)) {
            int tw = L.nudgeSeg.right - L.nudgeSeg.left;
            if (tw > 0) {
                int idx = clampi(((x - L.nudgeSeg.left) * 3) / tw, 0, 2);
                g_cfg.nudgeStep = nudgeChoices[idx];
                config_save();
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return;
        }
        for (int i = 0; i < HK_COUNT; i++) {
            if (pt_in(L.hkPill[i], x, y)) {
                g_recHotkey = i;
                hotkeys_unregister_all();
                InvalidateRect(hwnd, NULL, FALSE);
                return;
            }
        }
    }
}

/* ---------------- 托盘菜单 ---------------- */
static void tray_add(HWND hwnd) {
    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = TRAY_ID;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_TRAY;
    nid.hIcon = LoadIconW(g_inst, MAKEINTRESOURCEW(1));
    if (!nid.hIcon) nid.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    copy_wstr(nid.szTip, 128, L"准星工具");
    Shell_NotifyIconW(NIM_ADD, &nid);
}

static void tray_remove(HWND hwnd) {
    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = TRAY_ID;
    Shell_NotifyIconW(NIM_DELETE, &nid);
}

static void show_settings(void) {
    if (!g_settings) return;
    if (IsIconic(g_settings)) ShowWindow(g_settings, SW_RESTORE);
    else ShowWindow(g_settings, SW_SHOW);
    SetForegroundWindow(g_settings);
    InvalidateRect(g_settings, NULL, FALSE);
}

static void tray_menu(HWND hwnd) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    Preset *p = cur_preset();
    AppendMenuW(menu, MF_STRING, MENU_SETTINGS, L"打开设置");
    AppendMenuW(menu, MF_STRING, MENU_TOGGLE, g_visible ? L"隐藏准星" : L"显示准星");
    AppendMenuW(menu, MF_STRING, MENU_FPS, g_cfg.showFps ? L"隐藏帧率" : L"显示帧率");
    if (g_cfg.showFps) {
        AppendMenuW(menu, MF_STRING, MENU_FPS_UNLOCK, g_fpsUnlocked ? L"锁定帧率位置" : L"解锁拖拽帧率");
        if (g_fps.state == FPS_STATE_NO_PERM) {
            AppendMenuW(menu, MF_STRING, MENU_ELEVATE, L"以管理员重启测帧率");
        }
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);

    HMENU subPreset = CreatePopupMenu();
    if (subPreset) {
        for (int i = 0; i < PRESET_N; i++) {
            AppendMenuW(subPreset, MF_STRING | (i == g_cfg.activePreset ? MF_CHECKED : 0),
                        MENU_PRESET_BASE + i, g_cfg.presets[i].name);
        }
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)subPreset, L"切换预设");
    }
    HMENU subStyle = CreatePopupMenu();
    if (subStyle) {
        for (int i = 0; i < STYLE_N; i++) {
            AppendMenuW(subStyle, MF_STRING | (!p->useCustomPng && i == p->style ? MF_CHECKED : 0),
                        MENU_STYLE_BASE + i, styleNames[i]);
        }
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)subStyle, L"切换样式");
    }
    HMENU subColor = CreatePopupMenu();
    if (subColor) {
        for (int i = 0; i < PALETTE_N; i++) {
            AppendMenuW(subColor, MF_STRING | (!p->useCustomPng && i == p->color ? MF_CHECKED : 0),
                        MENU_COLOR_BASE + i, colorNames[i]);
        }
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)subColor, L"切换颜色");
    }

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    if (g_monitorCount > 1) AppendMenuW(menu, MF_STRING, MENU_MONITOR, L"切换显示器");
    AppendMenuW(menu, MF_STRING, MENU_CENTER, L"回到中心");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, MENU_EXIT, L"退出");

    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

/* ---------------- 窗口过程 ---------------- */
static void resize_settings_for_dpi(HWND hwnd, UINT dpi, const RECT *suggested) {
    g_scale = dpi / 96.0f;
    if (g_scale < 0.75f) g_scale = 1.0f;
    fonts_destroy();
    if (suggested) {
        SetWindowPos(hwnd, NULL, suggested->left, suggested->top,
                     suggested->right - suggested->left, suggested->bottom - suggested->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    } else {
        DWORD style = (DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE);
        RECT wr = {0, 0, S(SETTINGS_CW), S(SETTINGS_CH)};
        AdjustWindowRectExForDpi(&wr, style, FALSE, 0, dpi);
        SetWindowPos(hwnd, NULL, 0, 0, wr.right - wr.left, wr.bottom - wr.top,
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    InvalidateRect(hwnd, NULL, FALSE);
}

static LRESULT CALLBACK settings_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: settings_paint(hwnd); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            POINT pt; GetCursorPos(&pt); ScreenToClient(hwnd, &pt);
            RECT client; GetClientRect(hwnd, &client);
            Layout L = layout_calc(client.right);
            SetCursor(LoadCursorW(NULL, hit_clickable(&L, pt.x, pt.y) ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        break;
    case WM_LBUTTONDOWN: settings_click(hwnd, (short)LOWORD(lp), (short)HIWORD(lp)); return 0;
    case WM_MOUSEMOVE:
        if (g_dragSlider >= 0) {
            RECT client; GetClientRect(hwnd, &client);
            Layout L = layout_calc(client.right);
            slider_from_x(g_dragSlider, (short)LOWORD(lp), &L);
        }
        return 0;
    case WM_LBUTTONUP:
        if (g_dragSlider >= 0) {
            g_dragSlider = -1;
            ReleaseCapture();
            config_save();
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (g_dragSlider >= 0) { g_dragSlider = -1; config_save(); }
        return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (g_recHotkey >= 0) {
            UINT vk = (UINT)wp;
            if (vk == VK_CONTROL || vk == VK_MENU || vk == VK_SHIFT ||
                vk == VK_LCONTROL || vk == VK_RCONTROL ||
                vk == VK_LMENU || vk == VK_RMENU ||
                vk == VK_LSHIFT || vk == VK_RSHIFT ||
                vk == VK_LWIN || vk == VK_RWIN) {
                return 0;
            }
            if (vk == VK_ESCAPE) {
                g_recHotkey = -1;
                hotkeys_register_all();
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            UINT mod = 0;
            if (GetKeyState(VK_CONTROL) & 0x8000) mod |= MOD_CONTROL;
            if (GetKeyState(VK_MENU) & 0x8000)    mod |= MOD_ALT;
            if (GetKeyState(VK_SHIFT) & 0x8000)   mod |= MOD_SHIFT;
            if ((GetKeyState(VK_LWIN) & 0x8000) || (GetKeyState(VK_RWIN) & 0x8000)) mod |= MOD_WIN;
            if ((vk == VK_DELETE || vk == VK_BACK) && mod == 0) {
                g_cfg.hotkeys[g_recHotkey] = (HotkeyBind){0, 0};
            } else {
                g_cfg.hotkeys[g_recHotkey] = (HotkeyBind){mod, vk};
            }
            g_recHotkey = -1;
            hotkeys_register_all();
            config_save();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (wp == VK_ESCAPE) { ShowWindow(hwnd, SW_HIDE); return 0; }
        break;
    case WM_KILLFOCUS:
        if (g_recHotkey >= 0) {
            g_recHotkey = -1;
            hotkeys_register_all();
            InvalidateRect(hwnd, NULL, FALSE);
        }
        break;
    case WM_SETTINGCHANGE:
        if (g_cfg.theme == 0) {
            theme_refresh();
            InvalidateRect(hwnd, NULL, FALSE);
        }
        break;
    case WM_CLOSE: ShowWindow(hwnd, SW_HIDE); return 0;
    case WM_DPICHANGED:
        resize_settings_for_dpi(hwnd, HIWORD(wp), (const RECT *)lp);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* FPS HUD 自由拖拽窗口过程 */
static int g_fpsDragging = 0;
static POINT g_fpsDragStart;
static RECT g_fpsWinStart;

static LRESULT CALLBACK fps_overlay_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_LBUTTONDOWN:
        if (g_fpsUnlocked) {
            g_fpsDragging = 1;
            GetCursorPos(&g_fpsDragStart);
            GetWindowRect(hwnd, &g_fpsWinStart);
            SetCapture(hwnd);
            return 0;
        }
        break;
    case WM_MOUSEMOVE:
        if (g_fpsDragging) {
            POINT pt; GetCursorPos(&pt);
            int nx = g_fpsWinStart.left + (pt.x - g_fpsDragStart.x);
            int ny = g_fpsWinStart.top + (pt.y - g_fpsDragStart.y);
            SetWindowPos(hwnd, HWND_TOPMOST, nx, ny, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
            return 0;
        }
        break;
    case WM_LBUTTONUP:
        if (g_fpsDragging) {
            g_fpsDragging = 0;
            ReleaseCapture();
            RECT rc; GetWindowRect(hwnd, &rc);
            RECT mon = g_monitors[g_cfg.monitor];
            g_cfg.fpsCorner = 4;
            g_cfg.fpsX = rc.left - mon.left;
            g_cfg.fpsY = rc.top - mon.top;
            config_save();
            if (g_settings && IsWindowVisible(g_settings)) InvalidateRect(g_settings, NULL, FALSE);
            return 0;
        }
        break;
    case WM_CAPTURECHANGED:
        g_fpsDragging = 0;
        return 0;
    case WM_LBUTTONDBLCLK:
        if (g_fpsUnlocked) {
            g_fpsUnlocked = 0;
            fps_overlay_apply_exstyle();
            fps_overlay_update();
            if (g_settings && IsWindowVisible(g_settings)) InvalidateRect(g_settings, NULL, FALSE);
            return 0;
        }
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static int calc_nudge_delta(int dirId) {
    DWORD now = GetTickCount();
    int mult = (g_lastNudgeDir == dirId && now - g_lastNudgeTick < 220) ? 5 : 1;
    g_lastNudgeDir = dirId;
    g_lastNudgeTick = now;
    return g_cfg.nudgeStep * mult;
}

static LRESULT CALLBACK overlay_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (g_msgTaskbarCreated && msg == g_msgTaskbarCreated) {
        tray_add(hwnd);
        return 0;
    }
    switch (msg) {
    case WM_HOTKEY: {
        Preset *p = cur_preset();
        switch (wp) {
        case HK_SETTINGS:
            if (IsWindowVisible(g_settings)) ShowWindow(g_settings, SW_HIDE);
            else show_settings();
            break;
        case HK_HIDE: g_visible = !g_visible; overlay_update(); break;
        case HK_FPS:
            g_cfg.showFps = !g_cfg.showFps;
            config_save();
            fps_apply_state();
            if (g_settings && IsWindowVisible(g_settings)) InvalidateRect(g_settings, NULL, FALSE);
            break;
        case HK_CENTER: p->dx = p->dy = 0; config_save(); overlay_move_only(); break;
        case HK_MONITOR:
            monitors_refresh();
            g_cfg.monitor = (g_cfg.monitor + 1) % g_monitorCount;
            p->dx = p->dy = 0;
            config_save();
            apply_change();
            break;
        case HK_LEFT:  p->dx = clampi(p->dx - calc_nudge_delta(1), -4000, 4000); config_save(); overlay_move_only(); break;
        case HK_RIGHT: p->dx = clampi(p->dx + calc_nudge_delta(2), -4000, 4000); config_save(); overlay_move_only(); break;
        case HK_UP:    p->dy = clampi(p->dy - calc_nudge_delta(3), -4000, 4000); config_save(); overlay_move_only(); break;
        case HK_DOWN:  p->dy = clampi(p->dy + calc_nudge_delta(4), -4000, 4000); config_save(); overlay_move_only(); break;
        }
        return 0;
    }
    case WM_TIMER: {
        Preset *p = cur_preset();
        if (wp == TIMER_ADS && p->hideOnAds) {
            int ads = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
            if (ads != g_adsHidden) { g_adsHidden = ads; overlay_update(); }
        } else if (wp == TIMER_BLOOM && p->fireBloom) {
            HWND fg = GetForegroundWindow();
            int firing = (fg != g_settings && fg != g_editDlg && !g_fpsUnlocked) &&
                         ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);
            float prev = g_bloomOffset;
            if (firing) {
                g_bloomOffset += (9.0f - g_bloomOffset) * 0.42f;
            } else {
                g_bloomOffset *= 0.65f;
                if (g_bloomOffset < 0.15f) g_bloomOffset = 0.0f;
            }
            if (fabsf(g_bloomOffset - prev) > 0.2f || (g_bloomOffset == 0.0f && prev > 0.0f)) {
                overlay_update();
            }
        } else if (wp == TIMER_FPS && g_cfg.showFps) {
            fps_sample_update();
            fps_overlay_update();
            if (g_settings && IsWindowVisible(g_settings) && g_activeTab == 1) {
                InvalidateRect(g_settings, NULL, FALSE);
            }
        }
        return 0;
    }
    case WM_DISPLAYCHANGE:
        monitors_refresh();
        g_fps.refreshHz = get_refresh_hz();
        apply_change();
        return 0;
    case WM_TRAY:
        if (LOWORD(lp) == WM_LBUTTONDBLCLK) show_settings();
        else if (LOWORD(lp) == WM_RBUTTONUP) tray_menu(hwnd);
        return 0;
    case WM_COMMAND: {
        UINT id = LOWORD(wp);
        Preset *p = cur_preset();
        if (id >= MENU_STYLE_BASE && id < MENU_STYLE_BASE + STYLE_N) {
            p->style = (int)(id - MENU_STYLE_BASE);
            p->useCustomPng = 0;
            config_save();
            apply_change();
            return 0;
        }
        if (id >= MENU_COLOR_BASE && id < MENU_COLOR_BASE + PALETTE_N) {
            p->color = (int)(id - MENU_COLOR_BASE);
            p->useCustomPng = 0;
            config_save();
            apply_change();
            return 0;
        }
        if (id >= MENU_PRESET_BASE && id < MENU_PRESET_BASE + PRESET_N) {
            preset_switch((int)(id - MENU_PRESET_BASE), 1);
            return 0;
        }
        switch (id) {
        case MENU_SETTINGS: show_settings(); break;
        case MENU_TOGGLE: g_visible = !g_visible; overlay_update(); break;
        case MENU_FPS:
            g_cfg.showFps = !g_cfg.showFps;
            config_save();
            fps_apply_state();
            if (g_settings && IsWindowVisible(g_settings)) InvalidateRect(g_settings, NULL, FALSE);
            break;
        case MENU_FPS_UNLOCK:
            g_fpsUnlocked = !g_fpsUnlocked;
            fps_overlay_apply_exstyle();
            fps_overlay_update();
            if (g_settings && IsWindowVisible(g_settings)) InvalidateRect(g_settings, NULL, FALSE);
            break;
        case MENU_ELEVATE: relaunch_as_admin(); break;
        case MENU_MONITOR:
            monitors_refresh();
            g_cfg.monitor = (g_cfg.monitor + 1) % g_monitorCount;
            p->dx = p->dy = 0;
            config_save();
            apply_change();
            break;
        case MENU_CENTER: p->dx = p->dy = 0; config_save(); overlay_move_only(); break;
        case MENU_EXIT: DestroyWindow(hwnd); break;
        }
        return 0;
    }
    case WM_DESTROY:
        KillTimer(hwnd, TIMER_ADS);
        KillTimer(hwnd, TIMER_BLOOM);
        KillTimer(hwnd, TIMER_FPS);
        if (g_fgHook) { UnhookWinEvent(g_fgHook); g_fgHook = NULL; }
        hotkeys_unregister_all();
        fps_stop();
        tray_remove(hwnd);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ---------------- 入口 ---------------- */
static void enable_per_monitor_dpi(void) {
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (!u32) return;
    FARPROC raw = GetProcAddress(u32, "SetProcessDpiAwarenessContext");
    if (!raw) return;
    BOOL (WINAPI *setDpiCtx)(HANDLE) = NULL;
    memcpy(&setDpiCtx, &raw, sizeof(setDpiCtx));
    setDpiCtx((HANDLE)(INT_PTR)-4);
}

static HANDLE acquire_single_instance(int waitRestart) {
    DWORD tries = waitRestart ? 40 : 1;
    for (DWORD i = 0; i < tries; i++) {
        HANDLE mutex = CreateMutexW(NULL, FALSE, APP_MUTEX_NAME);
        if (!mutex) return NULL;
        if (GetLastError() != ERROR_ALREADY_EXISTS) return mutex;
        CloseHandle(mutex);
        if (i + 1 < tries) Sleep(100);
    }
    return NULL;
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    g_inst = inst;

    const wchar_t *cmdline = GetCommandLineW();
    int isRestartFps = cmdline && wcsstr(cmdline, L"--restart-fps") != NULL;

    HANDLE mutex = acquire_single_instance(isRestartFps);
    if (!mutex) {
        HWND existing = FindWindowW(L"ZhunSettings", NULL);
        if (existing) { ShowWindow(existing, SW_SHOW); SetForegroundWindow(existing); }
        return 0;
    }

    enable_per_monitor_dpi();

    GdiplusStartupInput gsi;
    memset(&gsi, 0, sizeof(gsi));
    gsi.GdiplusVersion = 1;
    if (GdiplusStartup(&g_gdiplus, &gsi, NULL) != Ok) {
        CloseHandle(mutex);
        return 1;
    }

    config_path();
    int firstRun = g_iniPath[0] && GetFileAttributesW(g_iniPath) == INVALID_FILE_ATTRIBUTES;
    config_load();
    if (isRestartFps) { g_cfg.showFps = 1; g_activeTab = 1; }
    monitors_refresh();
    autostart_refresh();
    theme_refresh();

    g_scale = GetDpiForSystem() / 96.0f;
    if (g_scale < 0.75f) g_scale = 1.0f;
    g_msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = overlay_proc;
    wc.hInstance = inst;
    wc.lpszClassName = L"ZhunOverlay";
    RegisterClassW(&wc);

    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = fps_overlay_proc;
    wc.hCursor = LoadCursorW(NULL, IDC_SIZEALL);
    wc.lpszClassName = L"ZhunFpsOverlay";
    RegisterClassW(&wc);

    wc.style = 0;
    wc.lpfnWndProc = settings_proc;
    wc.lpszClassName = L"ZhunSettings";
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    RegisterClassW(&wc);

    DWORD exOverlay = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST |
                      WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    g_overlay = CreateWindowExW(exOverlay, L"ZhunOverlay", L"准星工具", WS_POPUP,
                                0, 0, 10, 10, NULL, NULL, inst, NULL);
    g_fpsOverlay = CreateWindowExW(exOverlay, L"ZhunFpsOverlay", L"准星工具 FPS", WS_POPUP,
                                   0, 0, 10, 10, NULL, NULL, inst, NULL);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT wr = {0, 0, S(SETTINGS_CW), S(SETTINGS_CH)};
    AdjustWindowRectExForDpi(&wr, style, FALSE, 0, GetDpiForSystem());
    g_settings = CreateWindowExW(0, L"ZhunSettings", L"准星工具 — 设置", style,
                                 CW_USEDEFAULT, CW_USEDEFAULT, wr.right - wr.left, wr.bottom - wr.top,
                                 NULL, NULL, inst, NULL);
    if (g_settings) {
        apply_dwm_dark_titlebar(g_settings, T->dark);
        UINT wDpi = GetDpiForWindow(g_settings);
        if (wDpi > 0 && fabs(wDpi / 96.0 - g_scale) > 0.01) {
            resize_settings_for_dpi(g_settings, wDpi, NULL);
        }
    }

    hotkeys_register_all();
    g_fgHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
                               NULL, on_foreground_event, 0, 0,
                               WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);

    tray_add(g_overlay);
    overlay_update();
    fps_apply_state();
    if (firstRun || isRestartFps) show_settings();

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (g_editDlg && IsDialogMessageW(g_editDlg, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_fgHook) { UnhookWinEvent(g_fgHook); g_fgHook = NULL; }
    fps_stop();
    if (g_fps.lockInit) { DeleteCriticalSection(&g_fps.lock); g_fps.lockInit = 0; }
    if (g_fpsOverlay) { DestroyWindow(g_fpsOverlay); g_fpsOverlay = NULL; }
    if (g_editDlg) { DestroyWindow(g_editDlg); g_editDlg = NULL; }
    if (g_settings) { DestroyWindow(g_settings); g_settings = NULL; }
    png_cache_free();
    fonts_destroy();
    lbuf_free(&g_crossBuf);
    lbuf_free(&g_fpsBuf);
    GdiplusShutdown(g_gdiplus);
    CloseHandle(mutex);
    return 0;
}
