[English](HARDWARE.md) | **简体中文**

# 小米平板 7 Ultra（`jinghu`）硬件矩阵

本矩阵记录原厂平板和 O80 设备树中已经确认的板级事实。`源码参考`表示
PaeoniaOS 尚未在 `jinghu` 上完成构建或启动验证。

| 子系统 | 原厂板级证据 | PaeoniaOS 状态 |
| --- | --- | --- |
| 芯片 / 内存 | XRING O1，12 GiB，十核 | 复用 O1 公共层，Stage 0 |
| 屏幕 | 双 DSI DSC OLED，每路 1600x2136，合计 3200x2136，60/90/120 Hz | 已实机验证（`8fc02886bd19`，120 Hz 亮屏合成） |
| GPU | Immortalis-G925 MC16，原厂 `mali_kbase.ko` | Mali Hybris + Vulkan 已实机验证（`permissive-diagnostic`）；计划 PanVK 回退 |
| 触控 | `xiaomi-touch-jinghu`、Goodix GT7997F，`51x76` THP / `3200x2136` 横屏 | 已实机验证（`8fc02886bd19`，120 Hz THP + 息屏唤醒自动重校准） |
| USB / 调试 | `e1ac0000.dwc3` UDC，configfs `g1`（`12d1:5000` + `WINUSB`/`os_desc` + `ffs.hdc`） | 已实机验证（`8fc02886bd19`，`hdcd` 实时 `hdc shell`/`hilog` + 拔线独立开机） |
| 存储 | Slot-A `super` LP（`system_a`/`sys_prod_a`/`chip_prod_a` 只读 + `o80_data_a` 4512 MiB 读写 ext4+verity） | 已实机验证（`8fc02886bd19`，跨冷启保留 OOBE/设置与文件，未触碰物理 `userdata`） |
| 键盘 | Nanosic 磁吸键盘和触摸板 | 源码参考 |
| 音频 | 8 个 CS35L43/CS35L45 功放节点 | 源码参考 |
| 无线 | MT6639 Wi-Fi/蓝牙 | 需要原厂固件和 ABI |
| 电源 | MCA 电池/充电、Hall、USB-C | 源码参考 |
| 指纹 / 主动笔 | 私有 MITEE 与 BLE 协议 | 未验证 |

该平板 profile 不包含 `dijun` 手机的基带、1440x3200 屏幕、640 dpi 和双扬声器假设。
