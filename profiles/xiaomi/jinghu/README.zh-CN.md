[English](README.md) | **简体中文**

# 板级配置：小米平板 7 Ultra（`jinghu`）

该平板 profile 复用 XRING O1 公共适配，同时独立保存 O80 的屏幕、音频、触控和
键盘参数，避免混入 `dijun` 手机配置。

- 板级参数：[`board.conf`](board.conf)
- 硬件矩阵：[`HARDWARE.zh-CN.md`](HARDWARE.zh-CN.md)
- 离线 OOBE 裁剪清单：[`oobe/oobe_page.json`](oobe/oobe_page.json)
- 平板 SceneBoard 可选 SA 放行清单：[`sceneboard/sceneboard_optional_sa.list`](sceneboard/sceneboard_optional_sa.list)
- 机型清单：[`PaeoniaOS/devices/devices/xiaomi/jinghu/`](https://github.com/PaeoniaOS/devices/tree/main/devices/xiaomi/jinghu)
- O80 DTBO 来源：`xring-o1-kernel/boards/xiaomi/jinghu/entry06_id09080101_rev0.dts`

在 ABI、显示、输入、网络和回退门禁通过前，该 profile 保持 Stage 0。

构建 composer_vdi 时向 C++ 编译命令传入 board.conf 的 BOARD_COMPOSER_CPPFLAGS。
在 DRM 未给出内屏帧缓冲尺寸时，两个 DPU 分配路径会采用 3200×2136。
该开关只控制内屏默认值。外接 DP 的模式选择保持独立。校准挂载片段
[fstab.calibration.ro](fs/fstab.calibration.ro) 仅供离线复核，尚未接入启动链。
