#!/bin/bash
set -euo pipefail

clear
echo "========================================================"
echo "   Forest Green Compressor — 苹果电脑免密码一键安装程序"
echo "========================================================"
echo ""

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

if [ -d "$SCRIPT_DIR/Plugins/Forest Green Compressor.component" ]; then
    SRC_DIR="$SCRIPT_DIR/Plugins"
elif [ -d "$SCRIPT_DIR/Forest Green Compressor.component" ]; then
    SRC_DIR="$SCRIPT_DIR"
else
    echo "❌ 未找到插件文件，请确保先完整解压整个压缩包后再双击运行！"
    osascript -e 'display alert "未找到插件文件" message "请先完整解压整个 .zip 压缩包，不要在压缩包预览窗口内直接运行。" as critical' 2>/dev/null || true
    exit 1
fi

USER_AU_DIR="$HOME/Library/Audio/Plug-Ins/Components"
USER_VST3_DIR="$HOME/Library/Audio/Plug-Ins/VST3"

echo "1/4 正在准备个人音频插件目录..."
mkdir -p "$USER_AU_DIR" "$USER_VST3_DIR"

echo "2/4 正在复制 Audio Unit (.component) 与 VST3 (.vst3) 插件..."
rm -rf "$USER_AU_DIR/Forest Green Compressor.component"
rm -rf "$USER_VST3_DIR/Forest Green Compressor.vst3"

cp -R "$SRC_DIR/Forest Green Compressor.component" "$USER_AU_DIR/"
cp -R "$SRC_DIR/Forest Green Compressor.vst3" "$USER_VST3_DIR/"

echo "3/4 正在自动解除 macOS 安全隔离属性并校验本地签名..."
xattr -cr "$USER_AU_DIR/Forest Green Compressor.component" 2>/dev/null || true
xattr -cr "$USER_VST3_DIR/Forest Green Compressor.vst3" 2>/dev/null || true

codesign --force --deep -s - "$USER_AU_DIR/Forest Green Compressor.component" 2>/dev/null || true
codesign --force --deep -s - "$USER_VST3_DIR/Forest Green Compressor.vst3" 2>/dev/null || true

echo "4/4 正在刷新 Logic Pro 音频组件注册服务..."
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo ""
echo "✅ 安装成功！现在直接打开（或重启）Logic Pro 即可使用："
echo "   轨道【音频效果 (Audio FX)】-> Audio Units -> Gemini Audio -> Forest Green Compressor"
echo ""

osascript -e 'display dialog "🎉 Forest Green Compressor 已一键安装成功！\n\n已自动完成安全隔离解除与音频服务刷新。\n现在直接打开（或重启）Logic Pro，在轨道【音频效果 -> Audio Units -> Gemini Audio】中即可加载使用！" buttons {"太棒了"} default button 1 with title "Forest Green Compressor 安装完成"' 2>/dev/null || true

exit 0
