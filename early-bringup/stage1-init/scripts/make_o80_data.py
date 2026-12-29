#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build a deterministic 4512 MiB ext4+verity+journal image for jinghu o80_data_a.

Host-only utility (requires Linux e2fsprogs: mke2fs, debugfs, dumpe2fs, e2fsck).
Creates a clean persistent /data filesystem template sized to fit within the
existing Xiaomi Pad 7 Ultra (jinghu / O80) `super` physical partition alongside
read-only system_a, sys_prod_a, and chip_prod_a partitions without touching GPT,
system_b, or physical userdata.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import subprocess as sp
import tempfile
from pathlib import Path

DEFAULT_MIB = 4512
DEFAULT_UUID = "db9addba-5092-44d7-be90-2e72a3be9a34"
FAKE_TIME = "1717632000"


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        while True:
            chunk = f.read(8 * 1024 * 1024)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def build_ext4(path: Path, mib: int, uuid: str) -> None:
    env = dict(os.environ, E2FSPROGS_FAKE_TIME=FAKE_TIME, LC_ALL="C")
    with path.open("wb") as f:
        f.truncate(mib * 1024 * 1024)

    def run(*args: str) -> bytes:
        return sp.run(
            [*args, str(path)],
            env=env,
            stdout=sp.PIPE,
            stderr=sp.STDOUT,
            check=True,
        ).stdout

    run(
        "mke2fs", "-q", "-t", "ext4", "-m", "0", "-b", "4096",
        "-U", uuid, "-L", "j7data", "-J", "size=32",
        "-O", "has_journal,^orphan_file,verity",
        "-E", "lazy_itable_init=0,hash_seed=" + uuid,
    )
    label = "u:object_r:data_file:s0"
    run("debugfs", "-w", "-R", "set_inode_field / mode 040771")
    run("debugfs", "-w", "-R", "ea_set / security.selinux " + label)
    if label.encode() not in run("debugfs", "-R", "ea_list /") or b"0771" not in run("debugfs", "-R", "stat /"):
        raise ValueError("ext4 root / verification failed")

    hdr = run("dumpe2fs", "-h")
    if b"verity" not in hdr or b"has_journal" not in hdr:
        raise ValueError("missing verity or has_journal feature")

    for sub in ("", "/el1", "/el2", "/el1/bundle", "/el2/base", "/el2/database"):
        d = "/storage" + sub
        owner, access = (1000, "0711") if sub else (7003, "0775")
        context = "u:object_r:data_storage:s0"
        for cmd in (
            "mkdir " + d,
            f"set_inode_field {d} mode 04{access}",
            f"set_inode_field {d} uid {owner}",
            f"set_inode_field {d} gid {owner}",
            f"ea_set {d} security.selinux {context}",
        ):
            run("debugfs", "-w", "-R", cmd)
        st = run("debugfs", "-R", "stat " + d).decode().split()
        for key, value in (("Type:", "directory"), ("Mode:", access), ("User:", str(owner)), ("Group:", str(owner))):
            if st[st.index(key) + 1] != value:
                raise ValueError((d, key, value, st))
        if context.encode() not in run("debugfs", "-R", "ea_list " + d):
            raise ValueError(d + " context mismatch")

    run("e2fsck", "-fn")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", required=True, type=Path, help="Output ext4 image path (outside Git repo)")
    parser.add_argument("--meta", type=Path, help="Optional JSON manifest output path")
    parser.add_argument("--mib", type=int, default=DEFAULT_MIB, help="Image size in MiB (default: 4512)")
    parser.add_argument("--uuid", default=DEFAULT_UUID, help="Deterministic ext4 UUID")
    args = parser.parse_args()

    if os.name != "posix" or os.getuid() == 0:
        raise SystemExit("Run as a non-root user on Linux / WSL")
    out = args.out.resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=out.parent, prefix="o80_data-", suffix=".partial", delete=False) as tf:
        tmp = Path(tf.name)
    try:
        build_ext4(tmp, args.mib, args.uuid)
        digest = sha256_file(tmp)
        size = tmp.stat().st_size
        if size != args.mib * 1024 * 1024:
            raise ValueError(f"unexpected size {size}")
        tmp.replace(out)
    except Exception:
        if tmp.exists():
            tmp.unlink()
        raise

    spec = {
        "board": "jinghu",
        "part": "o80_data",
        "fs": "ext4",
        "mib": args.mib,
        "bytes": size,
        "uuid": args.uuid,
        "sha256": digest,
        "verity": True,
        "has_journal": True,
        "fsck_clean": True,
    }
    if args.meta:
        args.meta.resolve().write_text(json.dumps(spec, indent=2) + "\n", encoding="ascii")
    print(json.dumps(spec, indent=2), flush=True)


if __name__ == "__main__":
    main()
