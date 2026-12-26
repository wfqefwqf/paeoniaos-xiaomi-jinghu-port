[English](README.md) | **简体中文**

# 小米平板 7 Ultra（`jinghu`）O80 板级 DTBO 输入目录

> **半成品 / Stage 0 声明**：本目录属于尚未完成的 Stage 0 板级移植工程。为规避设备树源码版权风险并遵守零二进制规范，本仓库**不托管**任何预编译 `.dtbo` 或反编译得到的厂商全量 `.dts` 文件。

`entry06_id09080101_rev0.dts`（对应真机 `ro.boot.dtbo_idx=6`、`id=0x09080101`、根节点 `compatible = "XiaoMi,Xring_o1-o80-pad"`）已在 `.gitignore` 中排除，由设备持有人基于本人设备的本地只读备份 `dtbo_a.img`（BYOF）在本地动态提取并反编译生成：

```bash
# 仅校验本地 dtbo_a.img 中的 O80 条目头（不生成文件）：
python3 scripts/extract_jinghu_dts.py --dtbo-img /path/outside/git/dtbo_a.img --info-only

# 在 Linux / WSL 环境下调用 dtc 本地反编译生成 boards/xiaomi/jinghu/entry06_id09080101_rev0.dts：
python3 scripts/extract_jinghu_dts.py --dtbo-img /path/outside/git/dtbo_a.img
```

生成路径 `boards/xiaomi/jinghu/entry06_id09080101_rev0.dts` 与 [`devices/xiaomi/jinghu/device.yaml`](../../../devices/xiaomi/jinghu/device.yaml) 中的 `kernel.dtbo_target` 以及 [`patches/xiaomi-xring-o1-kernel/0001-makefile-jinghu-dtbo-target.patch`](../../../patches/xiaomi-xring-o1-kernel/0001-makefile-jinghu-dtbo-target.patch) 中的 `jinghu-dtbo` 构建目标严格一致。请勿将本地生成的 `.dts` 或 `.dtbo` 提交至 Git。
