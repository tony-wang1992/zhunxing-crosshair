<div align="center">

<img src="docs/icon.svg" width="112" alt="准星工具图标">

# 准星工具

**极简、轻量、中文界面的 Windows 十字准星叠加与实时帧率工具**

纯 C17 原生实现 · 单文件约 158 KB · 免安装 · 无联网 · 无遥测 · 零注入

[![平台](https://img.shields.io/badge/平台-Windows%2010%20%7C%2011-0071E3)](#下载)
[![语言](https://img.shields.io/badge/语言-C17-1D1D1F)](#从源码编译)
[![版本](https://img.shields.io/badge/版本-v1.1.0-30D158)](https://github.com/tony-wang1992/zhunxing-crosshair/releases/latest)
[![许可证](https://img.shields.io/badge/许可证-MIT-86868B)](LICENSE)
[![构建](https://github.com/tony-wang1992/zhunxing-crosshair/actions/workflows/build.yml/badge.svg)](https://github.com/tony-wang1992/zhunxing-crosshair/actions/workflows/build.yml)

### [⬇ 下载 v1.1.0 最新版](https://github.com/tony-wang1992/zhunxing-crosshair/releases/latest) &nbsp;·&nbsp; [🌐 在线交互预览与下载页](https://tony-wang1992.github.io/zhunxing-crosshair/)

</div>

---

## 实机模拟效果

准星工具只在屏幕正中叠加可定制的准星，并可选在角落显示基于 Windows 原生 ETW 的实时帧率 HUD：**不注入游戏进程、不读取游戏内存、不修改游戏文件**。

<div align="center">
<img src="docs/preview-gameplay-sim.png" width="900" alt="准星工具 v1.1.0 模拟游戏叠加效果与实时帧率曲线 HUD">
</div>

## 真实界面预览（v1.1.0 · 2× 高分屏）

| 准星页（浅色） | 帧率 HUD 页 | 预设与深色模式 | 自定义热键 |
| :---: | :---: | :---: | :---: |
| <img src="docs/preview-tab-crosshair-light.png" width="210" alt="准星页浅色"> | <img src="docs/preview-tab-fps.png" width="210" alt="帧率页"> | <img src="docs/preview-tab-presets.png" width="210" alt="预设页深色"> | <img src="docs/preview-tab-hotkeys.png" width="210" alt="热键页"> |

> 四标签紧凑布局（`420×648`），支持跟随系统 / 浅色 / 深色外观并自动联动 Windows 深色标题栏。

## 八种准星样式

全部由代码矢量绘制，任意缩放都清晰；也支持导入透明 PNG / BMP / ICO 图片作为自定义准星。

<div align="center">
<img src="docs/preview-styles.png" width="820" alt="八种准星样式">
</div>

| 样式 | 特点 | 适合 |
|---|---|---|
| **十字** | 经典四向短线，中心留白 | 通用 FPS |
| **圆环** | 细环 + 环外四刻度 | 圈定目标范围 |
| **取景** | 四角括号，不挡中心视野 | 追求克制与辨识度 |
| **四点** | 四个呼吸点 | 极简视野 |
| **菱形** | 菱形轮廓 + 中心点 | 明确边界感 |
| **T 型** | 去除上臂 | 爆头线预瞄 |
| **圆点** | 纯净实心瞄点 | 极简点射 |
| **狙击** | Mil-Dot 分划刻度十字 | 中远距离压枪与测距 |

## 下载

前往 [**GitHub Releases 下载页**](https://github.com/tony-wang1992/zhunxing-crosshair/releases/latest) 或 [**在线交互预览与下载站**](https://tony-wang1992.github.io/zhunxing-crosshair/)：

| 文件 | 说明 |
|---|---|
| **[zhunxing.exe](https://github.com/tony-wang1992/zhunxing-crosshair/releases/latest/download/zhunxing.exe)** | 程序本体，约 158 KB，免安装双击即用（推荐） |
| **[zhunxing-v1.1.0.zip](https://github.com/tony-wang1992/zhunxing-crosshair/releases/download/v1.1.0/zhunxing-v1.1.0.zip)** | 程序本体 + 中文说明打包版 |
| **[SHA256SUMS.txt](https://github.com/tony-wang1992/zhunxing-crosshair/releases/download/v1.1.0/SHA256SUMS.txt)** | 校验值，用于核对完整性 |

系统要求：**Windows 10 / 11（64 位）**，无需任何运行时。PowerShell 校验：

```powershell
Get-FileHash .\zhunxing.exe -Algorithm SHA256 | Select-Object Hash
```

> **首次运行提示**：未签名开源程序可能触发 Windows SmartScreen，点击 **更多信息 → 仍要运行** 即可。

## 核心功能

- **准星定制**：8 种矢量样式、大小（8–80 px）、线宽、间隙、透明度、8 色、中心点、等比透明描边、动态防裁切
- **自定义图片**：支持导入透明 PNG / BMP / ICO 准星图案（GDI+ 原生解码，零第三方依赖）
- **动态反馈**：开镜隐藏（右键按下隐藏）、开火扩散（左键按下平滑扩张并阻尼回弹）
- **实时帧率 HUD（ETW）**：监听 Windows 原生 `Microsoft-Windows-DXGI`（含 MPO Event 55）与 `Microsoft-Windows-D3D9` 事件（零注入、零钩子）；支持实时 FPS、帧时间 `ms`、`1% Low`、迷你帧时间曲线（Sparkline）、四角或**解锁自由拖拽**定位、透明度与缩放调节
- **多套预设与自动切换**：内置 4 套可编辑预设，可绑定前台游戏进程名（如 `cs2.exe`），仅读窗口元数据，切换游戏时自动套用（兼容 `v1.0.0` 旧版 `zhun.ini`）
- **外观主题**：跟随系统 / 浅色 / 深色模式，自动同步 Windows 深色标题栏
- **自定义快捷键**：9 个全局热键支持点击录制 / 解绑与冲突提示；方向键支持 `1 / 5 / 10 px` 步长且连按两次自动 ×5 加速
- **事件驱动置顶守护**：通过 `EVENT_SYSTEM_FOREGROUND` 按需恢复置顶 Z 序，零轮询开销
- **托盘与系统集成**：托盘二级子菜单秒切预设 / 样式 / 颜色；`explorer.exe` 重启自动恢复托盘图标；支持开机自启、单实例、配置便携
- **零联网**：无网络代码、无遥测、无自动更新

## 关于实时帧率权限

Windows 的 ETW 实时会话默认需要以下任一权限（启动时默认**不强弹 UAC**）：

1. **免管理员方案（推荐）**：管理员 PowerShell 运行一次并注销重新登录，之后双击普通运行即可采集实时游戏帧率：
   ```powershell
   net localgroup "Performance Log Users" "$env:USERNAME" /add
   ```
2. **按需提权**：开启帧率后，在设置「帧率」页或托盘菜单点击 **「以管理员重启测帧率」**。

> 注：未提权且未加入该组时，程序不会用显示器刷新率伪造游戏帧率，而是诚实显示 `需权限` 及当前显示器刷新率（Hz）。

## 快捷键（默认，均可自定义）

| 快捷键 | 作用 |
|---|---|
| `Ctrl + Alt + Shift + X` | 显示 / 隐藏设置 |
| `Ctrl + Alt + Shift + H` | 显示 / 隐藏准星 |
| `Ctrl + Alt + Shift + F` | 显示 / 隐藏实时帧率 |
| `Ctrl + Alt + Shift + C` | 回到屏幕中心 |
| `Ctrl + Alt + Shift + M` | 切换到下一台显示器 |
| `Ctrl + Alt + Shift + 方向键` | 微调位置（连按两次加速 ×5） |

## 兼容性与限制

| 场景 | 是否可用 |
|---|---|
| 窗口 / 无边框全屏游戏 | ✅ 可用 |
| 独占全屏游戏 | ❌ 叠加窗口会被盖住，请改无边框 |
| 桌面、浏览器、视频、办公软件 | ✅ 可用 |
| 多显示器 / Per-Monitor 高 DPI | ✅ 可用 |
| 帧率采集（DX10/11/12/D3D9 及 DXGI 互操作 Vulkan） | ✅ 可用（需管理员或 Performance Log Users） |

**关于封号**：本工具仅创建置顶叠加窗并使用系统 ETW 诊断接口，不注入、不读内存、不改文件。不同游戏反作弊策略不同，**竞技游戏使用前请确认官方规则**。

## 从源码编译

只需 Zig（推荐）或 MinGW-w64 / MSVC，无第三方 C 库。

```bash
# 1. 生成图标（可选，CI 会自动执行）
pip install pillow
python tools/make_assets.py --icon-only

# 2a. Linux / macOS 使用 Zig 交叉编译
./build.sh

# 2b. 直接使用 MinGW-w64（Windows）
windres -c 65001 src/app.rc -O coff -o dist/app.res
gcc -std=c17 -O2 -Wall -Wextra -Werror \
  -o dist/zhunxing.exe src/main.c dist/app.res \
  -lgdiplus -luser32 -lgdi32 -lshell32 -ladvapi32 \
  -Wl,--subsystem,windows -s
```

## 项目结构

```
├── src/
│   ├── main.c          # 主程序（8 种准星 / 自定义 PNG / ETW 帧率 / 预设 / 主题 / 热键）
│   └── app.rc          # 图标与版本信息资源（v1.1.0）
├── tools/
│   ├── make_assets.py  # 生成 ICO 图标与预览图
│   └── make_svg.py     # 生成 SVG 图标与矢量图
├── docs/               # 在线预览下载站（index.html）与 2× 真实截图
├── build.sh            # 一键交叉编译脚本（输出 dist/zhunxing.exe）
└── .github/workflows/  # CI 自动构建与发布
```

## 隐私与安全

- 静态导入仅含：`ADVAPI32 / GDI32 / gdiplus / KERNEL32 / msvcrt / SHELL32 / USER32`。
- `comdlg32.dll`（图片选择器）与 `dwmapi.dll`（深色标题栏）仅在需要时动态加载。
- 唯一本地写入：exe 同目录 `zhun.ini`（以及手动开启开机自启时的 `HKCU\...\Run` 项）。

## 许可证

[MIT](LICENSE) © tony-wang1992
