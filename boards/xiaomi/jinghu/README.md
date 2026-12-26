**English** | [简体中文](README.zh-CN.md)

# Xiaomi Pad 7 Ultra (`jinghu`) O80 Board DTBO Input

> **WIP / Stage 0 Notice**: This directory is part of an unfinished Stage 0 board-port package. It does **not** ship any prebuilt `.dtbo` or decompiled vendor `.dts` file in Git.

To avoid redistributing vendor-derived full DeviceTree sources or binary blobs, `entry06_id09080101_rev0.dts` (matching `ro.boot.dtbo_idx=6`, `id=0x09080101`, root compatible `XiaoMi,Xring_o1-o80-pad`) is excluded via `.gitignore` and generated locally from the device owner's read-only BYOF `dtbo_a.img` backup:

```bash
# Verify the O80 entry header without writing files:
python3 scripts/extract_jinghu_dts.py --dtbo-img /path/outside/git/dtbo_a.img --info-only

# Decompile entry 6 locally via dtc (Linux / WSL):
python3 scripts/extract_jinghu_dts.py --dtbo-img /path/outside/git/dtbo_a.img
```

The generated file path `boards/xiaomi/jinghu/entry06_id09080101_rev0.dts` matches `kernel.dtbo_target` in [`devices/xiaomi/jinghu/device.yaml`](../../../devices/xiaomi/jinghu/device.yaml) and the `jinghu-dtbo` target in [`patches/xiaomi-xring-o1-kernel/0001-makefile-jinghu-dtbo-target.patch`](../../../patches/xiaomi-xring-o1-kernel/0001-makefile-jinghu-dtbo-target.patch). Never commit the generated `.dts` or `.dtbo` to Git.
