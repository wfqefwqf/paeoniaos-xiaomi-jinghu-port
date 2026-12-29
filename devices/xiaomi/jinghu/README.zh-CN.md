[English](README.md) | **简体中文**

# 小米平板 7 Ultra（`jinghu`）— 板级移植清单

本清单描述已经实机确认的 `jinghu` / `25032RP42C` 平板板级资料。在 Wi-Fi、音频、SELinux Enforcing 等完整 Stage 1–4 门禁全部通过前，注册表阶段保持 `stage-0`；当前 Slot A 实验性诊断启动（`8fc02886bd19`，`permissive-diagnostic`）已验证拔线独立开机、`3200x2136@120Hz` SceneBoard 桌面、`120 Hz` THP 触控、`hdcd` USB 调试与 `super` 内持久化 `o80_data_a`。

- 芯片：小米玄戒 XRING O1
- 屏幕：双 DSI DSC OLED，3200x2136，120/90/60 Hz
- 输入：Goodix 触控、Nanosic 磁吸键盘/触摸板和 Hall
- 无线：MT6639 Wi-Fi/蓝牙
- 音频：原厂 O80 设备树中的 8 个 Cirrus 功放节点
- 私有边界：指纹和主动笔仍未验证

板级参考是 O80 DTBO 第 6 项。所有原厂固件和模块都保留在设备持有者的本地
BYOF 目录，不进入 Git。

小米平板 7 Ultra（`jinghu`）的目标槽位为 A 槽（`target_slot: "a"`），仅在现有 `super` 物理分区边界内重建所需 LP 表，严禁写入 `system_b` 或触及 GPT。校准分区只读配置目前只做过主机检查。
