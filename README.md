# NanoVNA-A / NanoVNA-H 2.8" 裸机固件

[English version](README_EN.md)

面向 **NanoVNA-H 2.8 英寸屏幕版本** 的 STM32F072 裸机固件。项目由
NanoVNA-H / DiSlord 系固件移植而来，去除了 ChibiOS，改为前后台主循环，
并加入中英文界面、USB MSC 读卡器、SD 卡文件浏览器等改动。

> **目标硬件**：NanoVNA-H，2.8 英寸 320×240 屏幕，STM32F072xB。
> 本构建不适用于 4.0 英寸 480×320 的 NanoVNA-H4 / STM32F303 版本。

原始 NanoVNA-H 硬件由 hugen79 设计，官方资料标称有效测量范围约 1.5 GHz。
本固件允许设置到 2 GHz（依靠 Si5351 谐波），但实际可用频率、动态范围和精度
仍取决于前端硬件、校准与测量条件。

## 1. 硬件支持

| 项目 | 支持情况 |
|---|---|
| MCU | STM32F072xB，Cortex-M0，48 MHz，128 KB Flash / 16 KB RAM |
| 屏幕 | 2.8 英寸 320×240，ILI9341 或 ST7789，启动时自动识别 |
| 显示接口 | SPI1 + DMA，双 cell 缓冲 |
| 触摸 | 四线电阻触摸，ADC 模拟看门狗检测 |
| 信号源 | Si5351 系列时钟发生器（固件含 Si5351A/MS5351/SJWCH5351 频段表），支持基频与奇次谐波输出 |
| 音频/采样 | AIC3204（TLV320AIC3204）+ I2S DMA |
| 存储 | microSD（SPI 模式 + FatFs），支持文件浏览器与 USB MSC |
| USB | USB Full-Speed：CDC 虚拟串口 + MSC 大容量存储 |
| 其他 | 拨杆/按键、电池电压测量、RTC/备份寄存器（取决于板卡 LSE 晶振）、软件 DFU |
| 测量点数 | 21～101 点 |
| 频率设置范围 | 600 Hz～2 GHz（谐波模式）；实际可用范围取决于前端硬件与校准 |

Flash 布局：

```text
0x08000000 ┌──────────────────────────────┐
           │ 102 KB 固件区                │
0x08019800 ├──────────────────────────────┤
           │ 4 × 6 KB 校准槽 + 2 KB 配置  │ 26 KB CALDATA
0x08020000 └──────────────────────────────┘
```

## 2. 相对原版的修改

本项目的直接基础是 NanoVNA-H / DiSlord 系固件，不是从零实现。主要改动：

### 2.1 架构与构建

- **移除 ChibiOS**，改为裸机前后台架构：
  - 主循环依次执行扫描、Shell、UI、LCD 绘制；
  - 仅保留 CMSIS 设备头文件、工程内 ST USB-FS-Device 库和直接寄存器外设驱动；
  - I2S DMA、EXTI、ADC、USB 使用固定 NVIC 优先级。
- Flash 由原来的 5 个校准槽改为 **4 个校准槽 + 配置页**，释放 6 KB 给固件；
  固件区从 96 KB 扩展到 102 KB。
- 默认使用 LTO、`-Os`、`nano.specs`；`dsp.c`、`vna_math.c` 单独 `-O2`。

### 2.2 界面与操作

- 新增 **English / 中文** 双语界面，可在 `CONFIG → LANGUAGE` 切换。
- 中文使用 12px 像素字体子集，ASCII 使用 10px/12px 字体；带黑色描边。
- 菜单改为分层双列显示；超过 8 项时使用 `MORE` 分页，滚轮越过页末直接翻页。
- 暂停改为长按拨杆或触摸屏，暂停时绘图区显示 `HOLD`。
- 新增 `STOP SWEEP ON MENU`（进入菜单时停止刷新）。
- `EXPERT SETTINGS → ADVANCED` 新增抗锯齿开关，默认关闭，切换后自动保存；
  开启后曲线和 Smith/导纳圆图背景网格均使用抗锯齿绘制。
- 高级菜单新增“显示时间”，在 HOLD 上方按 `YY-MM-DD` / `hh:mm:ss` 两行显示 RTC 时间，每秒刷新，随配置保存。
- 增加电池电压纵向显示、USB 连接指示、版本/硬件信息页。
- 新增 SD 卡文件浏览器、FAT32 格式化、BMP 截图、固件导出和命令脚本加载。
- 触摸校准、长按时间、语言等设置可保存。

### 2.3 USB 与存储

- USB CDC 虚拟串口保留，作为唯一控制台；**移除 USART 硬件串口控制台**。
- 新增 **USB MSC 读卡器模式**：设备重新枚举为大容量存储设备，可直接读写 SD 卡。
- USB 序列号使用 MCU 唯一 UID；电脑可能将其识别为新设备，COM 端口号会变化。
- 新增 SD 卡 FAT32 格式化（长按 1 秒确认）。
- 仅保留 BMP 截图，**移除 TIFF 截图**；移除手动 USB UID 选项。

### 2.4 可靠性与修复

- 校准/配置数据增加字段范围校验与校验和，坏 `.cal` 不会破坏当前配置。
- Flash 擦除/编程错误会向上返回；SD 保存检查短写和 `f_close()`。
- S1P/S2P、CMD 脚本和配置文件支持 CR/LF/CRLF，并检查读错误/短读。
- I2C、DSP、USB CDC/MSC 增加超时和状态复位。
- 修复数字键盘后缀缩放下溢、谐波查找越界、格式串、USB PMA 奇长度读取等问题。

### 2.5 已移除的功能

- ChibiOS 内核/HAL。
- USART 物理串口控制台。
- TIFF 截图格式。
- 手动 USB DEVICE UID 选择。
- 第 5 个校准槽。
- 顶层 `PAUSE` 菜单项和全部 `BACK` 菜单项（改为长按暂停/点击父菜单返回）。

### 2.6 当前构建资源

| 项目 | 占用 |
|---|---:|
| Flash | 103184 / 104448 B（98.79%） |
| RAM | 15060 / 16384 B（91.92%） |
| 栈剩余 | 1308 B |
| 校准/配置区 | 26 KB（独立于固件镜像） |

抗锯齿是运行时配置项，开启/关闭不改变 Flash/RAM 占用，只影响绘图
CPU 开销。当前 Flash 余量约 1.23 KB。

### 2.7 最近更新（2026-12-07）

- 新增运行时抗锯齿开关，覆盖测量曲线与 Smith/导纳圆图背景；修正混合颜色
  使用面板特殊像素格式导致的偏色问题。
- 新增“显示时间”选项，在 HOLD 上方显示 `YY-MM-DD` / `hh:mm:ss`，每秒刷新
  并随配置保存；HOLD 与时间整体下移 3px。
- 增加 RTC 1 Hz 唤醒中断，暂停扫描进入空闲时时间仍可刷新。
- 当前构建 Flash 103184 B、RAM 15060 B，0 警告。

## 3. 工具链与构建环境

### 3.1 必需工具

- `arm-none-eabi-gcc`：测试版本 **GNU Arm Embedded Toolchain 10.3.1**
- `make`（GNU Make）
- `dfu-util`（USB DFU 烧录，可选）
- SEGGER J-Link（SWD 烧录/调试，可选）
- Python 3 + Pillow（仅在重新生成字体时需要，TTF 需手动下载）

Ubuntu/Debian 可安装基础依赖（发行版工具链版本可能较旧，建议使用 ARM 官方
10.3.1 工具链）：

```bash
sudo apt install make gcc-arm-none-eabi dfu-util
```

### 3.2 构建

```bash
cd NanoVNA-A_F072
make            # 生成 build/NanoVNA_A.elf/.hex/.bin
make size       # 查看 Flash/RAM 占用
make clean      # 清理 build/obj
```

输出：

```text
build/NanoVNA_A.elf
build/NanoVNA_A.hex
build/NanoVNA_A.bin
```

抗锯齿为运行时设置，不需要重新编译：

```text
CONFIG → EXPERT SETTINGS → ADVANCED → ANTIALIAS
```

默认关闭，切换后自动写入配置。开启后曲线边缘做 RGB565 混合，Smith/导纳
圆图背景使用 2×2 超采样；Flash/RAM 占用不变，但重绘 CPU 开销增加，建议在
实机上确认刷新流畅度后按需使用。

Windows 建议使用 Git Bash 或 MSYS2，并把工具链 `bin` 目录加入 `PATH`。
Linux/macOS 安装 ARM GNU Toolchain 后直接执行上述命令。

### 3.3 字体资源与重新生成（可选）

> **注意**：重新生成字模需要 Fusion Pixel 的 TTF 源字体。日常编译直接使用
> 已生成的 `fonts/*.c`，不需要 Python 或 TTF；仅修改字符集或重新生成字模时
> 才需要按以下步骤手动下载字体。

如需重新生成字模（例如修改中文字符集），请按以下步骤操作：

1. 从 [Fusion Pixel Font Releases](https://github.com/TakWolf/fusion-pixel-font/releases)
   下载 10px/12px monospaced 简体中文 TTF，得到：
   - `fusion-pixel-10px-monospaced-zh_hans.ttf`
   - `fusion-pixel-12px-monospaced-zh_hans.ttf`
2. 将两个文件放到项目上一级的 `pixel_fonts/` 目录（即
   `firmware/pixel_fonts/`；目录不存在时请创建），或修改
   `tools/gen_font.py` 顶部的 `TTF10`/`TTF12` 路径。
3. 安装依赖并生成：

```bash
python -m pip install pillow
python tools/gen_font.py
```

脚本会重写以下文件：

```text
fonts/vna_fonts.h
fonts/font12_data.c
fonts/font10_data.c
fonts/legacy_symbols.c
```

生成完成后重新执行 `make clean && make`。字体子集的使用和再分发需遵守
Fusion Pixel Font 的 SIL OFL 1.1 许可证，详见第 5 节。

## 4. 烧录与升级注意事项

### 4.1 升级前

1. 备份 SD 卡中的截图、S1P/S2P、校准文件和脚本。
2. 记录当前校准槽和关键设置。
3. 保持 USB 供电稳定；升级过程中不要断电、拔线或复位。

### 4.2 进入 DFU

两种方式：

- 上电时短接/拉高 BOOT0，进入 STM32 系统 DFU；
- 固件内：`CONFIG → EXPERT SETTINGS → DFU → RESET AND ENTER DFU`。

### 4.3 DFU 烧录

```bash
dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D build/NanoVNA_A.bin
```

- `:leave` 表示烧录完成后自动离开 DFU 并复位。
- Windows 如无法识别 DFU 设备，请安装 WinUSB/libusb 驱动；Linux 检查 udev 权限。
- **不要使用全片擦除/mass erase**，否则 `0x08019800..0x0801FFFF` 的校准和配置区会被清除。
- 正常烧录 102 KB 固件不会覆盖 26 KB 校准区。

### 4.4 SWD/J-Link 烧录（可选）

工程提供 `program.jlink`，也可使用 J-Flash/OpenOCD：

```bash
make run
```

只写入 `0x08000000` 开始的固件区；同样避免全片擦除。

### 4.5 首次启动与校准迁移

- 从旧 5 槽固件升级时，首次启动会执行存储布局迁移：
  - 旧槽 0 被新固件区占用，不再保留；
  - 旧槽 1～4 对应新槽 0～3；
  - 自动加载槽记录会被清除。
- 升级后请进入 `RECALL` 检查校准槽；必要时重新校准并保存。
- 建议升级后重新保存一次当前校准和配置。

### 4.6 USB 与 SD 卡

- USB 序列号使用 MCU UID，升级后 COM 端口号可能变化。
- 进入 USB MSC 模式时 CDC 串口暂时消失，退出后恢复。
- MSC 模式下先在电脑上“安全弹出”，再单击设备按键退出。
- 格式化 SD 卡会清除全部数据；格式化和 MSC 读写期间不要拔卡。

## 5. 致谢与许可证

### 5.1 本项目

应用层源码沿用了 NanoVNA 系固件的 GPL 许可，源文件头声明为
**GNU GPL v3.0 or later（GPL-3.0-or-later）**。仓库当前未附顶层
`LICENSE`/`COPYING` 文件，具体以各源文件头为准。

工程内还包含按各自许可证分发的第三方组件，使用/再分发时请以对应文件头为准：

- ST USB-FS-Device 库（`USB/`）：**MCD-ST Liberty SW License Agreement V2**；
- CMSIS 头文件：**ARM BSD-3-Clause**；
- ChibiOS 派生的 `board.h`：**Apache-2.0**；
- Fusion Pixel 字体子集：**SIL OFL 1.1**。

### 5.2 第三方项目

| 项目 | 用途 | 许可证 |
|---|---|---|
| [TakWolf/fusion-pixel-font](https://github.com/TakWolf/fusion-pixel-font) | 12px 中文/10px ASCII 像素字体及字形子集 | **字体：[SIL OFL 1.1](https://github.com/TakWolf/fusion-pixel-font/blob/master/LICENSE-OFL)**；构建工具：[MIT](https://github.com/TakWolf/fusion-pixel-font/blob/master/LICENSE-MIT) |
| [hugen79/NanoVNA-H](https://github.com/hugen79/NanoVNA-H) | NanoVNA-H 硬件与固件基础 | **GPL-3.0-or-later**（源文件头声明；仓库未附顶层 LICENSE 文件） |
| [ttrftech/NanoVNA](https://github.com/ttrftech/NanoVNA) | 原始 NanoVNA 项目（edy555） | **GPL-3.0-or-later**（源文件头声明；仓库未附顶层 LICENSE 文件） |

特别感谢：

- **TakWolf / 像素字体工房**：Fusion Pixel Font 提供了本项目的中文像素字形。
  字体采用 SIL Open Font License 1.1，再分发固件或字体子集时请保留其版权与
  许可证声明。上游同时提供 MIT 许可的构建工具。
- **hugen79**：NanoVNA-H 硬件设计、固件与文档。
- **edy555 / TTRFTECH**：创建 NanoVNA 原始项目。
- **DiSlord**：持续改进测量、DSP、UI 与校准实现，本项目大量代码源于其工作。
- **cho45** 及所有 NanoVNA 社区贡献者。

> 各上游仓库的许可证以其 `LICENSE`/`COPYING` 文件及源文件头为准；本 README
> 仅作汇总说明，不替代原始许可证文本。
