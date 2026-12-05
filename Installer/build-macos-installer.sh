#!/bin/bash
set -euo pipefail

AU_SRC="${1:-build/ForestGreenCompressor_artefacts/Release/AU/Forest Green Compressor.component}"
VST3_SRC="${2:-build/ForestGreenCompressor_artefacts/Release/VST3/Forest Green Compressor.vst3}"
STAGE_DIR="${3:-dist/ForestGreenCompressor-macOS-Universal}"

SCRIPT_ROOT="$(cd "$(dirname "$0")" && pwd)"
WORK_DIR="build/pkg_staging"

if [ ! -d "$AU_SRC" ]; then
    echo "Error: AU bundle not found at: $AU_SRC"
    exit 1
fi
if [ ! -d "$VST3_SRC" ]; then
    echo "Error: VST3 bundle not found at: $VST3_SRC"
    exit 1
fi

rm -rf "$WORK_DIR" "$STAGE_DIR"
mkdir -p \
    "$WORK_DIR/payload_au/Library/Audio/Plug-Ins/Components" \
    "$WORK_DIR/payload_vst3/Library/Audio/Plug-Ins/VST3" \
    "$WORK_DIR/scripts_au" \
    "$WORK_DIR/scripts_vst3" \
    "$STAGE_DIR/Plugins"

# Copy signed bundles into installer payloads
cp -R "$AU_SRC"   "$WORK_DIR/payload_au/Library/Audio/Plug-Ins/Components/"
cp -R "$VST3_SRC" "$WORK_DIR/payload_vst3/Library/Audio/Plug-Ins/VST3/"

xattr -cr "$WORK_DIR/payload_au/Library/Audio/Plug-Ins/Components/Forest Green Compressor.component" 2>/dev/null || true
xattr -cr "$WORK_DIR/payload_vst3/Library/Audio/Plug-Ins/VST3/Forest Green Compressor.vst3" 2>/dev/null || true

# Prepare postinstall scripts with guaranteed Unix LF line endings and 0755 permissions
tr -d '\r' < "$SCRIPT_ROOT/scripts/postinstall-au"   > "$WORK_DIR/scripts_au/postinstall"
tr -d '\r' < "$SCRIPT_ROOT/scripts/postinstall-vst3" > "$WORK_DIR/scripts_vst3/postinstall"
chmod 755 "$WORK_DIR/scripts_au/postinstall" "$WORK_DIR/scripts_vst3/postinstall"

# Generate component plists with BundleIsRelocatable=false so Installer never relocates to build/Downloads folders
pkgbuild --analyze --root "$WORK_DIR/payload_au"   "$WORK_DIR/au_component.plist"
pkgbuild --analyze --root "$WORK_DIR/payload_vst3" "$WORK_DIR/vst3_component.plist"

python3 - "$WORK_DIR/au_component.plist" "$WORK_DIR/vst3_component.plist" << 'PYEOF'
import pathlib, plistlib, sys

for path_str in sys.argv[1:]:
    p = pathlib.Path(path_str)
    items = plistlib.loads(p.read_bytes())
    for entry in items:
        entry["BundleIsRelocatable"] = False
        entry["BundleHasStrictIdentifier"] = False
        entry["BundleOverwriteAction"] = "upgrade"
    p.write_bytes(plistlib.dumps(items))
PYEOF

# Build sub-packages
pkgbuild \
    --root "$WORK_DIR/payload_au" \
    --component-plist "$WORK_DIR/au_component.plist" \
    --scripts "$WORK_DIR/scripts_au" \
    --identifier "com.geminiaudio.forestgreencompressor.pkg.au" \
    --version "1.0.0" \
    --install-location "/" \
    "$WORK_DIR/ForestGreen-AU.pkg"

pkgbuild \
    --root "$WORK_DIR/payload_vst3" \
    --component-plist "$WORK_DIR/vst3_component.plist" \
    --scripts "$WORK_DIR/scripts_vst3" \
    --identifier "com.geminiaudio.forestgreencompressor.pkg.vst3" \
    --version "1.0.0" \
    --install-location "/" \
    "$WORK_DIR/ForestGreen-VST3.pkg"

# Build unified graphical macOS .pkg installer
mkdir -p "$WORK_DIR/resources"
tr -d '\r' < "$SCRIPT_ROOT/resources/welcome.html"    > "$WORK_DIR/resources/welcome.html"
tr -d '\r' < "$SCRIPT_ROOT/resources/conclusion.html" > "$WORK_DIR/resources/conclusion.html"
tr -d '\r' < "$SCRIPT_ROOT/distribution.xml"          > "$WORK_DIR/distribution.xml"

productbuild \
    --distribution "$WORK_DIR/distribution.xml" \
    --resources "$WORK_DIR/resources" \
    --package-path "$WORK_DIR" \
    "$STAGE_DIR/一键安装 Forest Green Compressor.pkg"

# Also include zero-password double-click .command installer, uninstaller, and raw bundles
tr -d '\r' < "$SCRIPT_ROOT/双击一键安装 (免密码).command" > "$STAGE_DIR/双击一键安装 (免密码).command"
tr -d '\r' < "$SCRIPT_ROOT/双击一键卸载.command"         > "$STAGE_DIR/双击一键卸载.command"
chmod 755 "$STAGE_DIR/双击一键安装 (免密码).command" "$STAGE_DIR/双击一键卸载.command"

cp -R "$AU_SRC"   "$STAGE_DIR/Plugins/"
cp -R "$VST3_SRC" "$STAGE_DIR/Plugins/"
cp "$SCRIPT_ROOT/../README.md" "$STAGE_DIR/README.md"

echo "=== Successfully built macOS 1-Click Installer Package ==="
ls -lh "$STAGE_DIR"
