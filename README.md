# Forest Green Compressor（森林绿光耦压缩效果器插件）

> **编译与校验状态**：已配置 GitHub Actions 云端自动化流水线（[`build-macos.yml`](.github/workflows/build-macos.yml)），每次推送自动编译 **macOS 通用二进制（`arm64` + `x86_64`）** 的 **Audio Unit (`.component`)** 与 **VST3 (`.vst3`)**，通过 Apple 官方 **`auval`（`aufx FgCp GmAu`）** 校验，并自动打包 **macOS 原生图形一键安装器（`.pkg`）**。

---

## 苹果电脑（Logic Pro）傻瓜式一键安装（无需敲代码）

从 GitHub 仓库顶部的 **Actions -> 最新成功任务 -> Artifacts** 下载 **`ForestGreenCompressor-macOS-Universal.zip`** 并双击解压后，文件夹内包含以下内容：

```text
ForestGreenCompressor-macOS-Universal/
├── 一键安装 Forest Green Compressor.pkg      <-- 【推荐】苹果原生图形化安装向导
├── 双击一键安装 (免密码).command              <-- 【备选】免开机密码一键装入当前用户目录
├── 双击一键卸载.command                      <-- 随时一键彻底卸载清理
├── README.md                                 <-- 本说明文档
└── Plugins/                                  <-- 原始 .component 与 .vst3 插件包（手动备用）
```

### 方式一：图形化向导一键安装（最推荐，零命令行）

1. 在解压后的文件夹中，**按住 `Control` 键点击（或右键点击）** **`一键安装 Forest Green Compressor.pkg`**，选择 **“打开”**。
   - *注：若 macOS（如 Sequoia 15+）首次拦截提示“无法验证开发者”，只需打开 **系统设置 → 隐私与安全性**，拉到底部点击一次 **“仍要打开 (Open Anyway)”** 即可。*
2. 跟随弹出的中文安装向导点击 **“继续 → 安装”**（安装器会自动放入标准插件目录、**自动解除苹果安全隔离属性 `xattr -cr`**，并自动刷新音频组件服务）。
3. 直接打开（或重启）**Logic Pro**，在任意轨道的 **音频效果（Audio FX）** 插槽中选择：
   **`Audio Units` → `Gemini Audio` → `Forest Green Compressor`** 即可使用！

### 方式二：免开机密码双击脚本安装

如果不方便输入电脑管理员密码，也可以右键点击 **`双击一键安装 (免密码).command`** → 选择 **“打开”**，脚本会自动把插件装入当前账号目录、清除安全隔离标记并弹出“安装完成”提示框。

> 如需卸载，随时右键打开 **`双击一键卸载.command`** 即可一键清理干净。

---

## 进阶参考：手动安装与 Logic Pro 重新扫描插件方法

若需手动放置 `Plugins/` 目录下的插件或手动排障，可参考以下步骤：

1. **手动放置路径**：
   - Audio Unit（Logic Pro 专用）：`~/Library/Audio/Plug-Ins/Components/`（或 `/Library/Audio/Plug-Ins/Components/`）
   - VST3（Cubase / Reaper / Live 等）：`~/Library/Audio/Plug-Ins/VST3/`
2. **手动解除苹果安全隔离属性（终端命令）**：
   ```bash
   xattr -cr ~/Library/Audio/Plug-Ins/Components/"Forest Green Compressor.component"
   killall -9 AudioComponentRegistrar 2>/dev/null || true
   ```
3. **在 Logic Pro 插件管理器中重新扫描**：
   - 打开顶部菜单 **Logic Pro → 设置（Settings）→ 插件管理器（Plug-in Manager...）**。
   - 在左侧选择厂商 **`Gemini Audio`**，选中 **`Forest Green Compressor`**，点击右下角 **“重设并重新扫描选定部分”（Reset & Rescan Selection）** 并确保勾选 **“使用”**。

---

## 功能与电路建模简介

本项目基于经典精品单块 **Mad Professor Forest Green Compressor** 电路原理图与实机外观，采用 **C++20 + JUCE 8** 实现**基于电路拓扑的灰盒数字信号处理建模（Circuit-Informed Gray-Box DSP Modeling）**：

- **光耦反馈动态核心（`AD797` + `CdS LDR`）**：还原 `Q4 (BC550C)` 分负载倒相器、`C10/C11` 侧链高通滤波与 `1N914 + Q2/Q3` 全波整流驱动红光 LED 照射光敏电阻的物理惯性，具备程序依赖型启动与无抽吸感的双阶段对数释放。
- **4 倍过采样模拟染色（`2SK170` JFET + `BC560C` BJT）**：内置 4× 多相 IIR 过采样抑制混叠失真，还原温润偶次谐波与软削波。
- **旋钮与开关功能**：
  - **`LEVEL`**：中位 `0.0 dB` 单位增益，顺时针最高提供 `+18.0 dB` 增益补偿。
  - **`COMPR.`**：控制 `COMP A500K` 光耦反馈环路压缩深度与自然增益托举。
  - **`TONE`**：还原 `TONE 20KA` 无源 RC 倾斜均衡网络（`960 Hz` 轴心 `±6.0 dB` 明暗调节）。
  - **`SUST. / COMP.`**：`COMP.` 模式保留通透凌厉的拨片冲击感；`SUST.` 模式激活 `C12/R26` 延音特性，提升弱音敏感度、延音保持与 `1.75 kHz` 泛音光泽。
  - **金属踩钉开关（Footswitch）**：相位对齐无爆音硬旁通，联动顶部呼吸红光 LED 与宿主旁通按钮。
- **纯矢量视网膜界面**：深森林绿金属烤漆颗粒外壳、复古亮黄羽翼丝印、底部专属 **Gemini 双子座四芒星铭牌**，支持等比缩放、滚轮微调、双击复位与悬停/拖拽精确数值浮窗。

---

## 本地编译与打包指南（macOS 开发者）

```bash
# 1. 编译通用二进制 AU 与 VST3
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release --parallel

# 2. 生成一键安装器 (.pkg + .command)
chmod +x Installer/build-macos-installer.sh
./Installer/build-macos-installer.sh
```
