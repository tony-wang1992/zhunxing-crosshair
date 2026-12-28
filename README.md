<div align="center">

<img src="docs/icon.svg" width="128" alt="准星工具图标">

# 准星工具

**极简、轻量、中文界面的 Windows 十字准星叠加工具**

纯 C 原生实现 · 单文件 128 KB · 免安装 · 无联网 · 无遥测

[![平台](https://img.shields.io/badge/平台-Windows%2010%20%7C%2011-0071E3)](#下载)
[![语言](https://img.shields.io/badge/语言-C17-1D1D1F)](#从源码编译)
[![体积](https://img.shields.io/badge/体积-128%20KB-30D158)](#下载)
[![许可证](https://img.shields.io/badge/许可证-MIT-86868B)](LICENSE)
[![构建](https://github.com/tony-wang1992/zhunxing-crosshair/actions/workflows/build.yml/badge.svg)](https://github.com/tony-wang1992/zhunxing-crosshair/actions/workflows/build.yml)

### [⬇ 下载最新版](https://github.com/tony-wang1992/zhunxing-crosshair/releases/latest)

</div>

---

## 这是什么

准星工具在屏幕正中叠加一个可定制的十字准星，帮你在没有准星或准星不清晰的游戏里始终看清瞄准点。它只是一个透明、置顶、鼠标穿透的窗口：**不注入游戏进程、不读取游戏内存、不修改游戏文件**。

市面上的同类工具大多是 Electron 应用，动辄上百 MB。本项目用纯 C + Win32/GDI+ 原生重写，成品只有一个 128 KB 的 exe，双击即用，关掉即走，不留后台服务。

<div align="center">
<img src="docs/settings.svg" width="360" alt="设置界面">
</div>

> 上图为设置界面设计图，与程序内界面一致。所有设置改动实时生效，拖动滑杆时准星同步变化。

## 五种准星样式

全部由代码矢量绘制，任意缩放都清晰，不依赖图片素材。

<div align="center">
<img src="docs/styles.svg" width="860" alt="五种准星样式">
</div>

| 样式 | 特点 | 适合 |
|---|---|---|
| **十字** | 经典四向短线，中心留白 | 通用 FPS |
| **圆环** | 细环 + 环外四刻度 | 喜欢圈定目标范围 |
| **取景** | 四角括号，借相机对焦框的语言，不挡视野 | 追求克制与辨识度（推荐） |
| **四点** | 只有四个呼吸点 | 极简主义，几乎不遮挡画面 |
| **菱形** | 菱形轮廓 + 中心点 | 需要明确边界感 |

## 功能

- **外观定制**：大小（8–80 px）、线宽、中心间隙、透明度、8 种系统色、中心点开关、黑色描边（亮背景下更醒目）
- **开镜隐藏**：按住鼠标右键开镜时自动隐藏准星，松开恢复
- **多显示器**：一键切换准星所在屏幕，支持高 DPI 缩放
- **逐像素微调**：快捷键把准星挪到任意位置，不止屏幕正中
- **托盘常驻**：中文托盘菜单，关闭设置窗口后安静待在托盘
- **开机自启**：可选，写入当前用户注册表 Run 项，随时可关
- **配置便携**：设置保存在 exe 同目录 `zhun.ini`，拷走 exe 即带走配置；删掉 ini 即恢复默认
- **单实例**：重复双击不会开出第二个准星，而是唤出设置窗口
- **零联网**：程序不包含任何网络代码，不自动更新，不收集任何数据

## 下载

### 方式一：GitHub Releases（推荐）

前往 [**Releases 页面**](https://github.com/tony-wang1992/zhunxing-crosshair/releases/latest)，下载：

| 文件 | 说明 |
|---|---|
| `zhunxing.exe` | 程序本体，128 KB，免安装，双击运行 |
| `zhunxing-v1.0.0.zip` | 程序 + 使用说明的打包版 |
| `SHA256SUMS.txt` | 校验值，核对下载文件是否完整 |

系统要求：**Windows 10 / 11（64 位）**，无需安装任何运行时。文件名用英文是为了避开 GitHub 对中文附件名的处理，下载后改名为「准星工具.exe」不影响使用。

### 首次运行提示

程序未做代码签名，Windows SmartScreen 可能弹出「Windows 已保护你的电脑」。这是未签名新程序的正常提示，点击 **更多信息 → 仍要运行** 即可。介意的话可以按下方步骤从源码自行编译，产物与发布版一致。

### 卸载

删除 exe 和同目录的 `zhun.ini` 即可，不写系统目录、不装服务。若开启过开机自启，先在设置里关掉再删除。

## 使用方法

1. 双击 `zhunxing.exe`，首次运行自动打开设置窗口，准星出现在屏幕正中。
2. 游戏内把显示模式设为 **窗口** 或 **无边框全屏**（独占全屏下叠加窗口会被游戏盖住，这是所有同类工具的共同原理限制）。
3. 在设置里选样式、调大小和颜色，改动实时生效。
4. 关闭设置窗口后程序留在系统托盘，右键托盘图标可打开设置、隐藏准星、回到中心或退出。

### 快捷键

| 快捷键 | 作用 |
|---|---|
| `Ctrl + Alt + Shift + X` | 打开 / 关闭设置 |
| `Ctrl + Alt + Shift + H` | 显示 / 隐藏准星 |
| `Ctrl + Alt + Shift + C` | 回到屏幕中心 |
| `Ctrl + Alt + Shift + M` | 切换到下一台显示器 |
| `Ctrl + Alt + Shift + 方向键` | 逐像素微调位置 |

## 兼容性与限制

| 场景 | 是否可用 |
|---|---|
| 窗口 / 无边框全屏游戏 | ✅ 可用 |
| 独占全屏游戏 | ❌ 准星被游戏画面盖住，请改无边框 |
| Vulkan 渲染游戏（如彩虹六号、赛博朋克 2077） | ❌ 叠加层不渲染 |
| 桌面、浏览器、视频、办公软件 | ✅ 可用 |
| 多显示器 / 高 DPI | ✅ 可用 |

**关于封号**：本工具只是屏幕叠加，不触碰游戏进程与文件，原理上与显示器自带准星、显卡驱动叠加层相同。但不同游戏的规则不同，个别游戏明确禁止一切准星叠加工具。**竞技游戏使用前请先确认该游戏的官方规则**，作者不对违规使用造成的账号处罚负责。

## 隐私与安全

- 无网络代码：不链接任何网络库，可用任意工具核查导入表（仅 `user32 / gdi32 / gdiplus / shell32 / advapi32 / kernel32`）。
- 无遥测、无统计、无自动更新。
- 唯一写入：exe 同目录的 `zhun.ini` 配置；开启开机自启时写入一条当前用户注册表 Run 项。
- 源码全部公开，发布版由 GitHub Actions 从本仓库源码自动编译，构建过程公开可查。

## 从源码编译

需要 Zig（推荐，跨平台）或 MinGW-w64 / MSVC。图标由脚本生成，需要 Python + Pillow。

```bash
# 1. 生成图标
pip install pillow
python tools/make_assets.py

# 2a. Linux / macOS 上交叉编译 Windows 版
./build.sh

# 2b. 或直接用 zig
zig rc src/app.rc dist/app.res
zig cc -target x86_64-windows-gnu -std=c17 -O2 \
  -o dist/zhunxing.exe src/main.c dist/app.res \
  -lgdiplus -luser32 -lgdi32 -lshell32 -ladvapi32 \
  -Wl,--subsystem,windows -s
```

Windows 上用 MinGW 的命令相同（去掉 `-target`）。MSVC 可用 `cl /O2 /utf-8 src\main.c` 配合 `rc src\app.rc` 编译，链接 `gdiplus.lib user32.lib gdi32.lib shell32.lib advapi32.lib`。

## 项目结构

```
├── src/
│   ├── main.c          # 全部程序逻辑（叠加窗口 / 设置界面 / 托盘 / 快捷键）
│   └── app.rc          # 图标与版本信息资源
├── tools/
│   ├── make_assets.py  # 生成图标 ICO 与预览图
│   └── make_svg.py     # 生成 README 用的 SVG 图
├── docs/               # README 配图（SVG）
├── build.sh            # 一键交叉编译脚本
└── .github/workflows/  # CI 自动构建与发布
```

## 常见问题

**准星不显示？**
先确认游戏是窗口或无边框全屏；再按 `Ctrl+Alt+Shift+H` 确认没有被隐藏；多显示器时按 `Ctrl+Alt+Shift+M` 切换屏幕，或在设置预览卡右下角点「显示器」切换。

**准星不在正中？**
按 `Ctrl+Alt+Shift+C` 回到中心。部分游戏的实际瞄准点与屏幕中心有偏差时，用方向键快捷键逐像素对齐。

**杀毒软件报警？**
未签名的自编译小工具偶有误报。源码公开，可自行编译或用 SHA256SUMS 核对发布文件。

**设置丢了？**
配置在 exe 同目录 `zhun.ini`。把 exe 放在只读目录（如 Program Files）时配置无法保存，请放到普通文件夹。

## 路线图

- [ ] 自定义准星图片导入（PNG）
- [ ] 按游戏保存多套预设
- [ ] 深色模式设置界面
- [ ] 自定义快捷键

## 参与贡献

欢迎 Issue 和 Pull Request。提交前请确保：代码保持 C17、无第三方依赖、界面文案为简体中文。详见 [CONTRIBUTING.md](CONTRIBUTING.md)。

## 许可证

[MIT](LICENSE) © tony-wang1992

本项目为独立原创实现，图标与准星造型均为原创设计，与任何同类商业或开源产品无隶属关系。
