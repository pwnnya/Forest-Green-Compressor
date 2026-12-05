# Forest Green Compressor（森林绿光耦压缩效果器插件）

> **编译与校验状态**：已配置 GitHub Actions 云端自动化流水线（[`build-macos.yml`](.github/workflows/build-macos.yml)），每次推送代码自动编译 **macOS 通用二进制（Universal Binary：`arm64` + `x86_64`）** 的 **Audio Unit (`.component`)** 与 **VST3 (`.vst3`)** 插件，自动执行临时签名并通过 Apple 官方 **`auval`（`aufx FgCp GmAu`）** 校验。

---

## 功能与电路建模简介

本项目基于经典精品单块 **Mad Professor Forest Green Compressor** 电路原理图与实机外观，采用 **C++20 + JUCE 8** 从零实现**基于电路拓扑的灰盒数字信号处理建模（Circuit-Informed Gray-Box DSP Modeling）**：

- **光耦反馈动态核心（`AD797` + `CdS LDR`）**：还原 `Q4 (BC550C)` 分负载倒相器、`C10/C11` 侧链高通滤波与 `1N914 + Q2/Q3` 全波整流驱动红光 LED 照射光敏电阻的物理惯性，具备程序依赖型启动（Program-Dependent Attack）与无抽吸感的双阶段对数式释放（Two-Stage Release）。
- **4 倍过采样模拟染色（`2SK170` JFET + `BC560C` BJT）**：内置 4× 多相 IIR 过采样（消除混叠失真且无预振铃），还原结型场效应管带来的温润偶次谐波与电源轨软削波（Soft Clipping）。
- **旋钮与开关映射**：
  - **`LEVEL`**：对应 `VOL B50K`，中位（12 点方向）为 `0.0 dB` 单位增益，顺时针最高提供 `+18.0 dB` 充足电平补偿。
  - **`COMPR.`**：对应 `COMP A500K` 对数电位器，控制光耦反馈环路压缩深度与自动增益托举。
  - **`TONE`**：还原 `TONE 20KA`（`C9/R12/C8`）无源 RC 倾斜滤波网络，以 `960 Hz` 为轴心平滑调节温暖厚实或清脆透亮的高频空气感（`±6.0 dB`）。
  - **`SUST. / COMP.`**：结合 `C12/R26` 延音支路与 `Q1` 并联瞬态通道；偏向 `COMP.` 保留通透凌厉的拨片冲击感，偏向 `SUST.` 提升弱音敏感度、绵长延音保持与中高频泛音光泽。
  - **金属踩钉开关（Footswitch）**：相位对齐无爆音硬旁通（Hard Bypass），与宿主原生旁通按钮及顶部红光 LED（随增益衰减量微弱呼吸闪烁）实时联动。
- **纯矢量视网膜界面（Retina Vector GUI）**：100% `juce::Graphics` 矢量绘制深森林绿金属烤漆颗粒外壳、复古亮黄羽翼丝印与底部专属 **Gemini 双子座四芒星铭牌**；支持窗口等比缩放、滚轮微调、双击复位及悬停/拖拽精确数值浮窗。

---

## 获取云端编译产物

1. 将本仓库推送到 GitHub。
2. 打开仓库顶部的 **Actions** 标签页，进入最新一次成功的 **Build macOS Universal Plugins (AU & VST3)** 任务（也可点击 **Run workflow** 手动触发）。
3. 在页面底部 **Artifacts** 区域下载 **`ForestGreenCompressor-macOS-Universal.zip`** 并解压。

---

## macOS（Logic Pro）一键安装步骤

### 方法一：终端一键安装并解除安全隔离（推荐）

解压下载的压缩包后，打开 macOS **终端（Terminal）**，进入解压后的文件夹（包含 `Forest Green Compressor.component` 的目录），直接复制执行以下命令：

```bash
# 1. 创建个人插件目录并复制 AU (.component) 与 VST3 (.vst3)
mkdir -p ~/Library/Audio/Plug-Ins/Components ~/Library/Audio/Plug-Ins/VST3
cp -R "Forest Green Compressor.component" ~/Library/Audio/Plug-Ins/Components/
cp -R "Forest Green Compressor.vst3" ~/Library/Audio/Plug-Ins/VST3/

# 2. 解除苹果 Gatekeeper 安全隔离属性（防止提示“已损坏”或无法打开）
xattr -cr ~/Library/Audio/Plug-Ins/Components/"Forest Green Compressor.component"
xattr -cr ~/Library/Audio/Plug-Ins/VST3/"Forest Green Compressor.vst3"

# 3. 刷新 macOS 音频组件注册服务
killall -9 AudioComponentRegistrar 2>/dev/null || true
```

### 方法二：访达（Finder）手动放置 + 解除隔离

1. **放入插件目录**：
   - 打开**访达（Finder）**，按下快捷键 `Command (⌘) + Shift + G`，输入以下路径并回车：
     ```text
     ~/Library/Audio/Plug-Ins/Components/
     ```
   - 将 **`Forest Green Compressor.component`** 拖入该文件夹中。
   - *(可选)* 如需在其它宿主（Cubase / Reaper / Ableton Live 等）中使用 VST3，可将 **`Forest Green Compressor.vst3`** 拖入 `~/Library/Audio/Plug-Ins/VST3/`。
2. **解除苹果安全隔离属性**：
   - 打开**终端（Terminal）**，运行以下命令清除隔离标记：
     ```bash
     xattr -cr ~/Library/Audio/Plug-Ins/Components/"Forest Green Compressor.component"
     ```

### 在 Logic Pro（逻辑专业版）中重新扫描插件

1. 启动（或重启）**Logic Pro**。
2. 在顶部菜单栏依次点击：**Logic Pro** -> **设置（Settings / 偏好设置 Preferences）** -> **插件管理器（Plug-in Manager...）**。
3. 在左侧厂商列表中找到 **`Gemini Audio`**，右侧即可看到 **`Forest Green Compressor`**。
4. 若首次未自动勾选或需要重新验证，选中 **`Forest Green Compressor`**，点击右下角的 **“重设并重新扫描选定部分”（Reset & Rescan Selection）**，确认兼容性显示为 **“已成功验证”** 并勾选 **“使用”（Use）**。
5. 在任意单声道或立体声音频轨道的 **音频效果（Audio FX）** 插槽中选择：`Audio Units` -> `Gemini Audio` -> `Forest Green Compressor` 即可开始使用。

---

## 本地编译指南（macOS 开发者）

环境要求：macOS 11.0+、Xcode Command Line Tools、CMake 3.24+（JUCE 8 由 CMake `FetchContent` 自动拉取，无需手动配置）。

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release --parallel
```

插件四字标识码（供 `auval` 调试使用）：
- **类型（Type）**：`aufx`
- **子类型（Plugin Code）**：`FgCp`
- **厂商代码（Manufacturer Code）**：`GmAu`
- **手动校验命令**：`auval -v aufx FgCp GmAu`
# Forest-Green-Compressor
