#!/bin/bash
set -euo pipefail

clear
echo "========================================================"
echo "   Forest Green Compressor — 一键卸载清理工具"
echo "========================================================"
echo ""

USER_AU="$HOME/Library/Audio/Plug-Ins/Components/Forest Green Compressor.component"
USER_VST3="$HOME/Library/Audio/Plug-Ins/VST3/Forest Green Compressor.vst3"
SYS_AU="/Library/Audio/Plug-Ins/Components/Forest Green Compressor.component"
SYS_VST3="/Library/Audio/Plug-Ins/VST3/Forest Green Compressor.vst3"

# Remove personal Plug-Ins copies without needing admin password
rm -rf "$USER_AU" "$USER_VST3"

# If system-wide .pkg installation exists, request standard macOS authorization dialog
if [ -d "$SYS_AU" ] || [ -d "$SYS_VST3" ]; then
    echo "检测到系统级 (.pkg) 安装文件，正在请求管理员授权清理..."
    osascript -e 'do shell script "rm -rf \"/Library/Audio/Plug-Ins/Components/Forest Green Compressor.component\" \"/Library/Audio/Plug-Ins/VST3/Forest Green Compressor.vst3\"; pkgutil --forget com.geminiaudio.forestgreencompressor.pkg.au >/dev/null 2>&1 || true; pkgutil --forget com.geminiaudio.forestgreencompressor.pkg.vst3 >/dev/null 2>&1 || true" with administrator privileges'
fi

killall -9 AudioComponentRegistrar 2>/dev/null || true

echo "✅ 已彻底卸载 Forest Green Compressor（AU 与 VST3）。"
osascript -e 'display dialog "Forest Green Compressor 已彻底卸载清理完毕。" buttons {"好的"} default button 1 with title "卸载完成"' 2>/dev/null || true

exit 0
