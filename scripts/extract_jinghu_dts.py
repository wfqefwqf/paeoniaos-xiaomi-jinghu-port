#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# SPDX-License-Identifier: Apache-2.0
"""Extract and decompile the Xiaomi Pad 7 Ultra (jinghu / O80) DTBO entry locally.

To avoid hosting vendor-derived full DTS or proprietary DTBO blobs in Git, this
script parses the device owner's local read-only `dtbo_a.img` backup (BYOF),
verifies that entry 6 matches the O80 board identifier (`id=0x09080101`, `rev=0`),
and invokes the local `dtc` compiler to emit:
  boards/xiaomi/jinghu/entry06_id09080101_rev0.dts

No device partitions are written and no network downloads are performed.
"""

from __future__ import annotations

import argparse
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

DT_TABLE_MAGIC = 0xD7B7AB1E
FDT_MAGIC = 0xD00DFEED
EXPECTED_INDEX = 6
EXPECTED_ID = 0x09080101
EXPECTED_REV = 0
EXPECTED_COMPAT = "XiaoMi,Xring_o1-o80-pad"


def extract_dtbo_entry(img_bytes: bytes, target_idx: int) -> dict[str, int | bytes]:
    if len(img_bytes) < 32:
        raise ValueError("Input file is too small to be an Android DTBO image (< 32 bytes).")

    magic, total_size, hdr_size, entry_size, entry_count, entries_off, page_size, version = (
        struct.unpack(">8I", img_bytes[:32])
    )
    if magic != DT_TABLE_MAGIC:
        raise ValueError(f"Invalid DTBO table magic: {magic:#010x} (expected {DT_TABLE_MAGIC:#010x}).")
    if target_idx < 0 or target_idx >= entry_count:
        raise ValueError(f"DTBO entry index {target_idx} out of range (entry_count={entry_count}).")

    pos = entries_off + target_idx * entry_size
    if pos + 16 > len(img_bytes):
        raise ValueError(f"Truncated DTBO entry header at offset {pos}.")

    dt_size, dt_offset, dt_id, dt_rev = struct.unpack(">4I", img_bytes[pos : pos + 16])
    if dt_offset + dt_size > len(img_bytes) or dt_size < 40:
        raise ValueError(f"Invalid DTBO payload bounds: offset={dt_offset}, size={dt_size}.")

    payload = img_bytes[dt_offset : dt_offset + dt_size]
    (fdt_magic,) = struct.unpack(">I", payload[:4])
    if fdt_magic != FDT_MAGIC:
        raise ValueError(
            f"Entry {target_idx} is not an uncompressed FDT blob (magic={fdt_magic:#010x})."
        )

    return {
        "index": target_idx,
        "size": dt_size,
        "offset": dt_offset,
        "id": dt_id,
        "rev": dt_rev,
        "total_entries": entry_count,
        "version": version,
        "page_size": page_size,
        "total_size": total_size,
        "blob": payload,
    }


def main() -> int:
    repo_root = Path(__file__).resolve().parents[1]
    default_out = repo_root / "boards" / "xiaomi" / "jinghu" / "entry06_id09080101_rev0.dts"

    ap = argparse.ArgumentParser(
        description="Generate boards/xiaomi/jinghu/entry06_id09080101_rev0.dts from local BYOF dtbo_a.img"
    )
    ap.add_argument(
        "--dtbo-img",
        required=True,
        type=Path,
        help="Path to local read-only dtbo_a.img backup (outside Git repository)",
    )
    ap.add_argument(
        "--out",
        default=default_out,
        type=Path,
        help=f"Output DTS path (default: {default_out})",
    )
    ap.add_argument(
        "--index",
        default=EXPECTED_INDEX,
        type=int,
        help=f"DTBO table index (default: {EXPECTED_INDEX}, matching ro.boot.dtbo_idx=6)",
    )
    ap.add_argument(
        "--dtc",
        default="dtc",
        help="Path or name of Device Tree Compiler binary (default: dtc)",
    )
    ap.add_argument(
        "--info-only",
        action="store_true",
        help="Inspect and verify the O80 DTBO entry header without invoking dtc",
    )
    args = ap.parse_args()

    img_path = args.dtbo_img.expanduser().resolve()
    if not img_path.is_file():
        print(f"ERROR: dtbo image not found: {img_path}", file=sys.stderr)
        return 2

    try:
        img_path.relative_to(repo_root)
        print(
            "ERROR: --dtbo-img points inside the Git repository. Keep BYOF backups outside Git.",
            file=sys.stderr,
        )
        return 2
    except ValueError:
        pass

    raw = img_path.read_bytes()
    entry = extract_dtbo_entry(raw, args.index)
    eid = int(entry["id"])
    erev = int(entry["rev"])
    esize = int(entry["size"])

    print(
        f"DTBO table verified: entries={entry['total_entries']} "
        f"selected=[{args.index}] id={eid:#010x} rev={erev} size={esize} bytes"
    )

    if eid != EXPECTED_ID or erev != EXPECTED_REV:
        print(
            f"ERROR: Entry {args.index} identity mismatch: got id={eid:#010x} rev={erev}, "
            f"expected id={EXPECTED_ID:#010x} rev={EXPECTED_REV} (Xiaomi Pad 7 Ultra O80).",
            file=sys.stderr,
        )
        return 1

    if args.info_only:
        return 0

    dtc_bin = shutil.which(args.dtc)
    if not dtc_bin:
        print(
            f"ERROR: '{args.dtc}' not found in PATH. Install device-tree-compiler (Linux/WSL) first.",
            file=sys.stderr,
        )
        return 2

    out_path = args.out.expanduser().resolve()
    out_path.parent.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory(prefix="jinghu-dtbo-") as tmpdir:
        tmp_dtbo = Path(tmpdir) / "entry06.dtbo"
        tmp_dts = Path(tmpdir) / "entry06.dts"
        tmp_dtbo.write_bytes(bytes(entry["blob"]))

        proc = subprocess.run(
            [dtc_bin, "-q", "-I", "dtb", "-O", "dts", "-o", str(tmp_dts), str(tmp_dtbo)],
            capture_output=True,
            text=True,
        )
        if proc.returncode != 0:
            print(f"ERROR: dtc failed (rc={proc.returncode}):\n{proc.stderr}", file=sys.stderr)
            return 1

        dts_text = tmp_dts.read_text(encoding="utf-8", errors="replace")
        if EXPECTED_COMPAT not in dts_text:
            print(
                f"ERROR: Decompiled DTS does not contain expected compatible '{EXPECTED_COMPAT}'.",
                file=sys.stderr,
            )
            return 1

        header = (
            "/* Auto-generated locally by scripts/extract_jinghu_dts.py from user's BYOF dtbo_a.img.\n"
            " * Do NOT commit this generated file to public Git repositories.\n"
            " */\n"
        )
        out_path.write_text(header + dts_text, encoding="utf-8", newline="\n")

    print(f"Generated local O80 DTS ({out_path.stat().st_size} bytes): {out_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
