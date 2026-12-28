#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Build the static AArch64 first-stage PID1 candidate for Xiaomi Pad 7 Ultra.
# This script only emits a local ELF. It never invokes adb, fastboot, or writes
# a boot partition.
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-"$ROOT/build/jinghu-stage1-init"}
CC=${CC:-aarch64-linux-gnu-gcc}

command -v "$CC" >/dev/null 2>&1 || {
    echo "missing AArch64 compiler: $CC" >&2
    exit 2
}

mkdir -p "$(dirname "$OUT")"
MODULES_DIR=${2:-"$(dirname "$OUT")"}
if [[ ! -r "$MODULES_DIR/jinghu_module_paths.inc" ]]; then
    echo "Generate jinghu_module_paths.inc from the audited O80 SDK closure with scripts/jinghu-module-paths.py" >&2
    exit 2
fi
"$CC" -static -O2 -Wall -Wextra \
    -DPAEONIA_STAGE1_LABEL=\"jinghu\" \
    -DPAEONIA_STAGE1_COMPAT_DIR=\"/jinghu-compat-v1\" \
    -DPAEONIA_JINGHU_MODULES=1 -I"$MODULES_DIR" \
    -DPAEONIA_STAGE1_RECOVERY_MODE_NAME=\"jinghu_recovery_mode\" \
    -DPAEONIA_DEFAULT_SLOT_SUFFIX=\"_a\" \
    -DPAEONIA_DEFAULT_SLOT_ENUM=STAGE1_SLOT_A \
    -DPAEONIA_DEFAULT_RECOVERY_PART=\"recovery_a\" \
    -I"$ROOT/src" -I"$ROOT/common" \
    "$ROOT/src/dijun_stage1_main.c" \
    "$ROOT/src/stage1_router.c" \
    "$ROOT/common/dijun_boot_ctrl.c" \
    "$ROOT/common/lz4_tiny.c" \
    -o "$OUT"

chmod 0755 "$OUT"
echo "built $OUT"
