[English](README.md) | **简体中文**

# 小米平板 7 Ultra（`jinghu`）— Stage 0 板级移植

本清单描述已经实机确认的 `jinghu` / `25032RP42C` 平板板级资料，不能表示
PaeoniaOS 已经在该设备启动。

- 芯片：小米玄戒 XRING O1
- 屏幕：双 DSI DSC OLED，3200x2136，120/90/60 Hz
- 输入：Goodix 触控、Nanosic 磁吸键盘/触摸板和 Hall
- 无线：MT6639 Wi-Fi/蓝牙
- 音频：原厂 O80 设备树中的 8 个 Cirrus 功放节点
- 私有边界：指纹和主动笔仍未验证

板级参考是 O80 DTBO 第 6 项。所有原厂固件和模块都保留在设备持有者的本地
BYOF 目录，不进入 Git。

该机 OS4.0.6.0 的虚拟 A/B 两份 LP 元数据指向重叠的 super 物理范围。清单中的 b 仅指规划目标，不能直接刷写已有逻辑分区。校准分区只读配置目前只做过主机检查。
