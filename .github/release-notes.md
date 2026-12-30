## 准星工具 v1.1.0

极简、轻量、中文界面的 Windows 十字准星叠加与 ETW 实时帧率工具。**纯 C17 原生实现，免安装、无联网、无遥测、零注入。**

> **[🌐 在线交互预览与下载页面](https://tony-wang1992.github.io/zhunxing-crosshair/)**（含实时准星模拟、开火扩散体验、可拖拽 FPS HUD 演示）

![模拟游戏叠加效果与实时帧率曲线 HUD](https://raw.githubusercontent.com/tony-wang1992/zhunxing-crosshair/main/docs/preview-gameplay-sim.png)

---

### 下载哪个文件

| 文件 | 说明 | 推荐场景 |
|---|---|---|
| **[zhunxing.exe](https://github.com/tony-wang1992/zhunxing-crosshair/releases/download/v1.1.0/zhunxing.exe)** | 程序本体（单文件，约 158 KB，免安装） | 双击即用（推荐） |
| **[zhunxing-v1.1.0.zip](https://github.com/tony-wang1992/zhunxing-crosshair/releases/download/v1.1.0/zhunxing-v1.1.0.zip)** | 程序本体 + 中文说明文档打包版 | 离线备份 / 首次下载 |
| **[SHA256SUMS.txt](https://github.com/tony-wang1992/zhunxing-crosshair/releases/download/v1.1.0/SHA256SUMS.txt)** | SHA256 官方校验值 | 核对下载完整性 |

**系统要求**：Windows 10 / 11（64 位），无需任何运行时。PowerShell 校验命令：

```powershell
Get-FileHash .\zhunxing.exe -Algorithm SHA256 | Select-Object Hash
```

> 首次运行提示：未签名个人开源程序可能弹出 Windows SmartScreen，点击 **更多信息 → 仍要运行** 即可。

---

### 界面与样式预览

| 准星页（浅色） | 帧率 HUD 页 | 预设与深色模式 |
| :---: | :---: | :---: |
| ![准星页](https://raw.githubusercontent.com/tony-wang1992/zhunxing-crosshair/main/docs/preview-tab-crosshair-light.png) | ![帧率页](https://raw.githubusercontent.com/tony-wang1992/zhunxing-crosshair/main/docs/preview-tab-fps.png) | ![预设页](https://raw.githubusercontent.com/tony-wang1992/zhunxing-crosshair/main/docs/preview-tab-presets.png) |

![八种准星样式](https://raw.githubusercontent.com/tony-wang1992/zhunxing-crosshair/main/docs/preview-styles.png)

---

### v1.1.0 更新内容

#### 新增功能
- **原生 ETW 实时帧率 HUD**：监听 `Microsoft-Windows-DXGI`（含 MPO Event 55）与 `Microsoft-Windows-D3D9` Present 事件，原理同 PresentMon，零注入、零钩子；支持实时 FPS、帧生成时间 `ms`、`1% Low`、迷你帧时间曲线（Sparkline）、透明度与缩放调节，以及 **解锁自由拖拽定位**
- **8 种矢量准星 + 自定义图片**：新增 **T 型 / 纯圆点 / 狙击 Mil-Dot**，支持 GDI+ 原生加载透明 **PNG / BMP / ICO**
- **动态反馈**：可选「开火扩散」（左键按住平滑扩张并阻尼回弹）与「开镜隐藏」（右键隐藏）
- **4 标签紧凑界面 & 深色模式**：重排为 `准星 / 帧率 / 预设 / 热键`（`420×648`），支持 **跟随系统 / 浅色 / 深色** 并联动 Windows 深色标题栏
- **4 套预设与按游戏自动切换**：可自定义名称并绑定游戏进程名（如 `cs2.exe`，仅读窗口元数据），切窗自动切换，兼容 `v1.0.0` 旧版 `zhun.ini`
- **自定义热键与快速微调**：全部 9 个热键支持录制、解绑与冲突状态提示；方向键支持 `1/5/10 px` 步长及双击 ×5 加速
- **事件驱动置顶守护**：通过 `EVENT_SYSTEM_FOREGROUND` 按需恢复置顶 Z 序，零轮询开销
- **托盘菜单增强**：增加秒切预设 / 样式 / 颜色子菜单、帧率开关与拖拽解锁、切换显示器

#### 关键修复与优化
- 修复「四点」小半径大间隙裁切、十字/圆环间隙反向穿心、四点与中心点黑色描边失效
- 修复 GDI+ `radius=0`（分割线）与极短滑杆参数异常，改用 `PixelFormat32bppPARGB` 预乘 Alpha
- 修复 Windows MSVCRT `swprintf` `%s` 宽字符乱码 Bug（统一改为 ISO C17 `%ls` / `%lc`）
- 缓存 `HFONT` 与 `LayeredBuf` 减少 GDI 句柄抖动；按需启停定时器；纯位移走 `SetWindowPos` 快路径
- 修复 `WM_CAPTURECHANGED` 滑杆卡死、托盘 `KB135788` 收起、`explorer.exe` 重启图标恢复与单实例句柄泄漏
- 统一 `build.sh` 与 `app.rc` 版本 `1.1.0` / 文件名 `zhunxing.exe`；GCC `-std=c17 -O2 -Wall -Wextra -Werror` 零警告

---

### 实时帧率权限说明

Windows ETW 实时会话默认需 **管理员权限** 或加入 **`Performance Log Users` 组**（平时启动默认**不弹 UAC**）：

- **方式一（推荐，免管理员）**：管理员 PowerShell 执行一次并注销重新登录：
  ```powershell
  net localgroup "Performance Log Users" "$env:USERNAME" /add
  ```
- **方式二（按需提权）**：开启帧率后在设置「帧率」页或托盘菜单点击 **「以管理员重启测帧率」**。

---

### 默认快捷键（全部可自定义）

| 快捷键 | 作用 |
|---|---|
| `Ctrl + Alt + Shift + X` | 显示 / 隐藏设置 |
| `Ctrl + Alt + Shift + H` | 显示 / 隐藏准星 |
| `Ctrl + Alt + Shift + F` | 显示 / 隐藏实时帧率 |
| `Ctrl + Alt + Shift + C` | 回到屏幕中心 |
| `Ctrl + Alt + Shift + M` | 切换显示器 |
| `Ctrl + Alt + Shift + 方向键` | 微调位置（双击加速 ×5） |

完整介绍与交互式预览见 [项目主页](https://github.com/tony-wang1992/zhunxing-crosshair) 与 [在线预览站](https://tony-wang1992.github.io/zhunxing-crosshair/)。
