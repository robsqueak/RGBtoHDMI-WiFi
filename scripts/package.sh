#!/bin/sh
# Package the current build/ output as a full + upgrade release.
# Usage: ./scripts/package.sh <build-dir> <release-name>
#   e.g. ./scripts/package.sh build/20261227-376b4908 RGBtoHDMI-WiFi-W001-W003-experimental
set -e
cd "$(dirname "$0")/.."
BUILD="${1:?build dir}"; NAME="${2:?release name}"
[ -d "$BUILD" ] || { echo "no such build dir: $BUILD" >&2; exit 1; }
STAGE="$(mktemp -d)"; trap 'rm -rf "$STAGE"' EXIT
mkdir -p "$STAGE/$NAME-full" "$STAGE/$NAME-upgrade"
# Full: kernels + boot firmware + configs + profiles from src/scripts
cp "$BUILD"/kernel*.img "$STAGE/$NAME-full/"
cp src/scripts/config.txt src/scripts/configA.txt src/scripts/default_config.txt \
   src/scripts/Use_ARM_Capture.bat src/scripts/Use_GPU_Capture.bat \
   src/scripts/firmware/* "$STAGE/$NAME-full/"
cp -a src/scripts/Profiles src/scripts/Resolutions src/scripts/Amiga_CPLD_Readme "$STAGE/$NAME-full/"
cp wifi.ini.example "$STAGE/$NAME-full/"
# Upgrade: kernels only (preserve user config/profiles)
cp "$BUILD"/kernel*.img "$STAGE/$NAME-upgrade/"
cp wifi.ini.example "$STAGE/$NAME-upgrade/"
for d in "$STAGE/$NAME-full" "$STAGE/$NAME-upgrade"; do
    cp docs/HARDWARE-TEST.md "$d/"
    cp "$BUILD/BUILD-MANIFEST.txt" "$d/" 2>/dev/null || true
    cp "$BUILD/SHA256SUMS" "$d/" 2>/dev/null || true
done
cat > "$STAGE/$NAME-full/INSTALL.md" <<'MD'
# Install (W001-W003 experimental)
1. Back up your existing SD card. Use a spare card if possible.
2. Full install: copy the contents of this folder to the SD card root.
   Upgrade: copy only kernelrpi.img (GPU) or kernelrpiA.img (ARM) over
   the existing file, keeping your config.txt and profiles.
3. Wi-Fi is disabled by default and no WLAN driver is linked in this
   release: copy wifi.ini.example to wifi.ini only to test fail-open
   behaviour. Capture must work with or without it.
4. Rollback: restore the original kernel file(s) from your backup.
MD
cp "$STAGE/$NAME-full/INSTALL.md" "$STAGE/$NAME-upgrade/INSTALL.md"
cat > "$STAGE/$NAME-full/RELEASE-NOTES.md" <<'MD'
# RGBtoHDMI-WiFi W001-W003 experimental
Wi-Fi screenshot subsystem (config, screenshot pipeline, HTTP handler)
implemented, host-tested and firmware-compiled. No WLAN driver is
linked: the backend reports unsupported and networking stays off.
Capture behaviour is unchanged. See docs/ROADMAP.md and
docs/VERSION-REGISTER.md. Not a stable release.
MD
cp "$STAGE/$NAME-full/RELEASE-NOTES.md" "$STAGE/$NAME-upgrade/RELEASE-NOTES.md"
OUT="${3:-$HOME/RGBtoHDMI-WiFi-Archive/releases}"
mkdir -p "$OUT"
( cd "$STAGE" && zip -qr "$OUT/$NAME-full.zip" "$NAME-full" && zip -qr "$OUT/$NAME-upgrade.zip" "$NAME-upgrade" )
( cd "$OUT" && sha256sum "$NAME-full.zip" "$NAME-upgrade.zip" > "$NAME-SHA256SUMS" && cat "$NAME-SHA256SUMS" )
echo "package.sh: PASS -> $OUT"
