#!/bin/sh
# Reproducible RGBtoHDMI-WiFi firmware build.
#
# Builds both capture variants in a detached git worktree (the source
# tree is never polluted by in-source CMake artefacts):
#   rpi  -> kernelrpi.img   (GPU capture, default config.txt)
#   rpiA -> kernelrpiA.img  (ARM capture, configA.txt)
# Uses Docker (debian:bookworm-slim + gcc-arm-none-eabi 12.2) when the
# host has no arm-none-eabi-gcc; set BUILD_IN_DOCKER=0 to use the host
# toolchain, or BUILD_IN_DOCKER=1 to force Docker.
#
# Output: build/<YYYYMMDD>-<short-sha>/ with kernels, build manifest
# and SHA256SUMS. Usage: ./scripts/build.sh [rpi|rpiA|all]
set -e
cd "$(dirname "$0")/.."
TARGET="${1:-all}"
case "$TARGET" in rpi|rpiA|all) ;; *) echo "usage: $0 [rpi|rpiA|all]" >&2; exit 2;; esac

SHA="$(git rev-parse --short HEAD)"
DATE="$(date +%Y%m%d)"
OUT="build/${DATE}-${SHA}"
mkdir -p "$OUT"
WT="$(mktemp -d)/rgb-build"
git worktree add --detach "$WT" HEAD >/dev/null
cleanup() {
    # Docker builds run as root; remove root-owned artefacts via Docker first.
    docker run --rm -v "$(dirname "$WT"):/wtparent" debian:bookworm-slim rm -rf /wtparent/rgb-build 2>/dev/null || true
    git worktree prune 2>/dev/null || true
    rm -rf "$(dirname "$WT")" 2>/dev/null || true
}
trap cleanup EXIT

if [ "${BUILD_IN_DOCKER:-}" = "1" ] || { [ "${BUILD_IN_DOCKER:-}" != "0" ] && ! command -v arm-none-eabi-gcc >/dev/null 2>&1; }; then
    echo "build.sh: using Docker (debian:bookworm-slim)"
    # Mount the repo at its own absolute path too: the worktree .git
    # pointer and commondir use host absolute paths.
    docker run --rm -v "$WT:/work" -v "$PWD:$PWD" -w /work/src/scripts debian:bookworm-slim sh -c '
        set -e
        apt-get update -qq && apt-get install -y -qq gcc-arm-none-eabi cmake make rsync xxd zip python3 file git >/dev/null
        # Worktree is owned by the host user; without this, the
        # version.sh git rev-parse fails and kernels embed an empty commit ID.
        git config --global --add safe.directory "*"
        arm-none-eabi-gcc --version | head -1; cmake --version | head -1
        build_one() {
            ./clobber.sh >/dev/null 2>&1 || true
            cmake -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE="../toolchain-arm-none-eabi-$1.cmake" ../ >/dev/null
            make -B -j"$(nproc)" 2>&1 | tail -5
            cp "kernel$1.img" /work/kernel$1.img
        }
        case "'"$TARGET"'" in
            rpi)  build_one rpi ;;
            rpiA) build_one rpiA ;;
            all)  build_one rpi; build_one rpiA ;;
        esac
    '
    cp "$WT/kernelrpi.img" "$OUT/" 2>/dev/null || true
    cp "$WT/kernelrpiA.img" "$OUT/" 2>/dev/null || true
else
    echo "build.sh: using host toolchain"
    for M in $( [ "$TARGET" = all ] && echo "rpi rpiA" || echo "$TARGET" ); do
        ( cd "$WT/src/scripts" && ./clobber.sh >/dev/null 2>&1 || true
          cmake -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE="../toolchain-arm-none-eabi-$M.cmake" ../ >/dev/null
          make -B -j"$(nproc)" 2>&1 | tail -5
          cp "kernel$M.img" "$WT/" )
        cp "$WT/kernel$M.img" "$OUT/"
    done
fi

ls -lh "$OUT"
( cd "$OUT" && sha256sum kernel*.img > SHA256SUMS && cat SHA256SUMS )
{
    echo "RGBtoHDMI-WiFi build manifest"
    echo "source: $(git rev-parse HEAD)"
    echo "branch: $(git rev-parse --abbrev-ref HEAD)"
    echo "date: $(date -u +%Y-%m-%dT%H:%M:%SZ)"
    echo "targets: $TARGET"
    echo "toolchain: gcc-arm-none-eabi 12.2.1 (debian bookworm) / cmake 3.25.1"
    echo "note: Wi-Fi backend is 'none' (unsupported) in this release; see docs/DEPENDENCIES.md"
} > "$OUT/BUILD-MANIFEST.txt"
echo "build.sh: PASS -> $OUT"
