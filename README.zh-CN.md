[English](README.md) | **简体中文**

# PaeoniaOS 小米平板 7 Ultra（`jinghu` / `O80`）板级移植整合仓库

> [!WARNING]
> **【醒目提示：本项目当前为早期移植归档（WIP），不可作为日常系统使用！】**
>
> - **真机实验里程碑（`8fc02886bd19`，Slot A，`permissive-diagnostic`，持久化 `o80_data_a`）**：已在小米平板 7 Ultra（代号 `jinghu`，项目代号 `O80`，型号 `25032RP42C`，玄戒 `XRING O1`）真机上跑通拔线独立开机（3 秒可选 ACM 握手窗）、`3200x2136` 双 DSI `120 Hz` 亮屏显示、Goodix GT7997F `120 Hz` THP 多点触控（含息屏唤醒自动重校准）、HUKS SA 3510 / WMS / SceneBoard 就绪、离线 OOBE 进入桌面、**`hdcd` USB 调试通道**（独立 `g1` `12d1:5000` + `WINUSB`/`os_desc` + `ffs.hdc` 安全切换，实机可用 `hdc shell` / `hilog`）以及 **`super` 内 `4,512 MiB` 持久化 `/data`**（`o80_data_a`，`ext4+verity+journal`，跨冷启保留 OOBE 状态、文件与用户设置，全程不碰物理 `userdata`）。
> - **尚未达到日常可用或阶段闭环**：SELinux Enforcing、MT6639 Wi-Fi/蓝牙、8 扬声器音频、相机、主动笔、指纹与深睡均**尚未**验收。
> - **严禁盲目刷机与越界写入**：
>   1. 严禁修改 GPT 或任何物理分区表，严禁触及 `xloader` / `bl2` / `bl31` / `uefi` / `tee` / `pvmfw` 等底层启动链分区；
>   2. 严禁写入 `system_b`，严禁擦除或格式化 `userdata` 及 `persist` / `nvram` / `nvdata` / `nvcfg` / `protect_*` 等校准分区。

---

## 1. 仓库定位与合规原则

本仓库将原本分散在多个上游工作树中的 **小米平板 7 Ultra（`jinghu`）自研板级适配源码与声明配置** 提纯整合至单一仓库，同时**每一层子目录均严格遵循 PaeoniaOS 官方仓库的目录命名规范**，方便直接审阅或拆分向上游提交 PR：

- **零第三方整仓代码**：不复制或打包任何上游/他人开源仓库完整源码，对官方共用仓已有文件的改动仅以最小 `.patch` 增量补丁提供。
- **零商业文件与零二进制**：严格遵守 PaeoniaOS `zero_remote_blobs: true` 与 `check_hygiene.py` 门禁，**不包含任何华为或小米商业系统包、闭源固件、内核模块（`.ko`）、动态库（`.so`）、应用包（`.hap`）或分区镜像（`.img` / `.erofs`）**。
- **零厂商全量 DTS 托管（脚本本地生成）**：为规避反编译厂商设备树源码的版权争议，`boards/xiaomi/jinghu/entry06_id09080101_rev0.dts` **不纳入 Git 托管**，改由 [`scripts/extract_jinghu_dts.py`](scripts/extract_jinghu_dts.py) 从设备持有人本地自备的原厂只读备份 `dtbo_a.img`（BYOF）动态校验并调用 `dtc` 生成。

---

## 2. 目录结构与官方仓库映射关系

```text
paeonia-xiaomi-jinghu/
├── README.zh-CN.md                # 简体中文主文档（半成品声明、目录映射、使用校验与参考项目清单）
├── README.md                      # 英文伴生说明文档
├── LICENSE                        # 默认开源许可证：Apache-2.0
├── LICENSE-GPL-2.0                # 内核配置与内核构建补丁许可证：GPL-2.0-only
├── .gitignore                     # 零二进制 / 零生成物拦截规则（含本地生成的 entry06*.dts）
├── .gitattributes                 # 统一 LF 行尾规范
│
├── devices/                       # 【严格对应官方 PaeoniaOS/devices 仓库目录】
│   └── xiaomi/
│       └── jinghu/
│           ├── device.yaml        # 符合 device.schema.json (Draft 2020-12, v1.0) 的机型清单
│           ├── capabilities.json  # 平板硬件能力与未验证边界声明
│           ├── tier0-preload.txt  # Stage 0 EROFS 免压热库预留清单
│           ├── README.md
│           └── README.zh-CN.md
│
├── profiles/                      # 【严格对应官方 PaeoniaOS-Devices/xiaomi-xring-o1-bsp 目录】
│   └── xiaomi/
│       └── jinghu/
│           ├── board.conf         # O80 平板参数（3200x2136 双 DSI、8 扬声器、Goodix 21360x32000 等）
│           ├── HARDWARE.md        # 英文板级硬件矩阵
│           ├── HARDWARE.zh-CN.md  # 中文板级硬件矩阵
│           ├── README.md
│           ├── README.zh-CN.md
│           ├── fs/
│           │   └── fstab.calibration.ro          # 校准分区只读挂载离线审计片段（禁止自动修复/格式化）
│           ├── oobe/
│           │   └── oobe_page.json                # 离线 OOBE 页面裁剪清单（跳过联网/云端/缺失 HAL 页）
│           └── sceneboard/
│               └── sceneboard_optional_sa.list   # 7U 平板专属 SceneBoard 可选 SA 放行清单
│
├── common/                        # 【严格对应官方 PaeoniaOS-Devices/xiaomi-xring-o1-bsp 新增头文件目录】
│   └── display-vdi/src/composer_vdi/
│       └── xring_panel_defaults.h # 通过 PAEONIA_BOARD_JINGHU 宏切换 3200x2136 内屏默认分辨率
│
├── early-bringup/                 # 【严格对应官方 PaeoniaOS/core 与板级早期启动源码目录】
│   ├── stage1-init/
│   │   ├── scripts/
│   │   │   ├── build-jinghu-stage1.sh    # AArch64 静态第一阶段 PID 1 本地构建脚本
│   │   │   ├── jinghu-module-paths.py    # 从 GKI SDK 审计闭包生成模块路径表（不复制 .ko）
│   │   │   └── make_o80_data.py          # 构建 super 内 4512 MiB 持久化 ext4+verity+journal 模板脚本
│   │   ├── src/
│   │   │   ├── stage1_board.h            # 板级编译期宏与默认槽位（Slot A）参数化抽象（默认保持 dijun 兼容）
│   │   │   └── jinghu_modules.inc        # O80 多批次 HWID 校验与早期 vendor_boot 模块加载器
│   │   └── tests/
│   │       └── test_jinghu_modules.c     # O80 34 项模块闭包、多批次 HWID 与看门狗容错单元测试
│   └── touch-thp/                        # Goodix GT7997F THP 多点触控解码器、守护与单测（Apache-2.0 / MIT）
│       ├── README.md
│       ├── src/
│       │   ├── jinghu_thp_decode.h       # 51x76 -> 3200x2136 横屏解码与 10 指跟踪（MIT）
│       │   └── jinghu_thp.inc            # 120Hz + 息屏唤醒自动重校准 + 漂移恢复 THP 守护（无坐标日志）
│       └── tests/
│           └── test_jinghu_thp.c         # 宿主机 ASan/UBSan 单元测试
│
├── configs/                       # 【严格对应官方 PaeoniaOS-Devices/xiaomi-xring-o1-kernel 目录】
│   └── 6.18/
│       └── jinghu-o80.config      # Linux 6.18 O80 内核配置片段（GPL-2.0-only）
│
├── boards/                        # 【严格对应官方 kernel 仓库 dtbo_target 所在目录】
│   └── xiaomi/
│       └── jinghu/
│           ├── README.md
│           └── README.zh-CN.md    # 说明 entry06_id09080101_rev0.dts 由本地脚本生成且不入库
│
├── patches/                       # 【对官方共用仓已有文件的最小增量补丁与 Linux 6.18.67 内核补丁】
│   ├── 30-lts-61867/              # Linux 6.18.67 内核兼容补丁（0014 coredump / 0015 ashmem，GPL-2.0-only）
│   ├── paeonia-core/
│   │   └── 0001-stage1-init-jinghu-board-hooks.patch
│   ├── xiaomi-xring-o1-bsp/
│   │   └── 0001-composer-vdi-xring-panel-defaults.patch
│   └── xiaomi-xring-o1-kernel/
│       └── 0001-makefile-jinghu-dtbo-target.patch
│
└── scripts/
    ├── extract_jinghu_dts.py      # 从本地自备 BYOF dtbo_a.img 校验提取并反编译 O80 entry06 DTS
    ├── validate_registry.py       # 零依赖设备清单注册表规范校验脚本
    └── check_hygiene.py           # 零二进制 / 零私钥 / 零宿主隐私路径 / DCO 1.1 门禁脚本
```

### 上游官方仓库基准 Commit 对照表

将本仓库还原到官方多仓工作树时，对应上游基准版本如下：

| 目标官方仓库 | 基准 Commit | 本整合仓对应的目录与补丁 |
| :--- | :--- | :--- |
| [`PaeoniaOS/devices`](https://github.com/PaeoniaOS/devices) | `7d7e351` | 复制 `devices/xiaomi/jinghu/` |
| [`PaeoniaOS/core`](https://github.com/PaeoniaOS/core) | `295240f` | 复制 `early-bringup/stage1-init/` 下新增文件，并应用 `patches/paeonia-core/0001-*.patch` |
| [`PaeoniaOS-Devices/xiaomi-xring-o1-bsp`](https://github.com/PaeoniaOS-Devices/xiaomi-xring-o1-bsp) | `48ab5e0` | 复制 `profiles/xiaomi/jinghu/` 与 `common/display-vdi/.../xring_panel_defaults.h`，并应用 `patches/xiaomi-xring-o1-bsp/0001-*.patch` |
| [`PaeoniaOS-Devices/xiaomi-xring-o1-kernel`](https://github.com/PaeoniaOS-Devices/xiaomi-xring-o1-kernel) | `ce4dc4f` | 复制 `configs/6.18/jinghu-o80.config`、`boards/xiaomi/jinghu/` 与 `patches/30-lts-61867/`，应用 `patches/xiaomi-xring-o1-kernel/0001-*.patch`，再运行 `extract_jinghu_dts.py` |

---

## 3. 本地设备树提取与门禁自检

### 3.1 从本地 BYOF 备份生成 O80 设备树（不入库）

请将您从本人小米平板 7 Ultra 提取的只读 `dtbo_a.img` 存放在**本 Git 仓库目录之外**，在安装了 `device-tree-compiler`（`dtc`）的 Linux / WSL 环境中执行：

```bash
# 仅校验 DTBO 表头与 O80 板级标识（entry 6, id=0x09080101, rev=0），不输出文件：
python3 scripts/extract_jinghu_dts.py --dtbo-img /path/outside/repo/dtbo_a.img --info-only

# 本地反编译生成 boards/xiaomi/jinghu/entry06_id09080101_rev0.dts（已被 .gitignore 忽略）：
python3 scripts/extract_jinghu_dts.py --dtbo-img /path/outside/repo/dtbo_a.img
```

脚本会自动核验 Android DTBO Magic、条目索引 `6`、板级 ID `0x09080101`、`rev=0` 以及根节点 `compatible = "XiaoMi,Xring_o1-o80-pad"`，若不匹配将立即报错退出，防止误用手机或其他机型镜像。

### 3.2 运行官方设备清单与卫生门禁校验

```bash
# 1. 零依赖校验 devices/xiaomi/jinghu/ 五件套与必填规则
python3 scripts/validate_registry.py

# 2. 若本地已安装 PaeoniaOS/builder，可对照公开 device.schema.json (Draft 2020-12) 完整校验
paeonia-builder validate-device devices/xiaomi/jinghu/device.yaml --json

# 3. 零二进制、零商业包、零隐私路径与 DCO 1.1 签名门禁检查
python3 scripts/check_hygiene.py
```

---

## 4. 参考项目与致谢清单

本项目在整理板级规范、共用芯片层适配与硬件拓扑交叉核对过程中，参考或依赖了以下开源项目与研究资料（按类别列出，不含任何闭源商业提取仓库）：

### 4.1 PaeoniaOS 官方基座与玄戒 O1 共用层（架构规范与补丁基线）

| 参考项目 | 开源许可证 | 本项目实际参考与依赖的具体内容 |
| :--- | :--- | :--- |
| [`PaeoniaOS/devices`](https://github.com/PaeoniaOS/devices) | `Apache-2.0` | `devices/<厂商>/<代号>/` 二级注册表五件套结构规范、注册表校验器、零二进制门禁脚本及同芯片 `dijun` 清单字段组织参考 |
| [`PaeoniaOS/builder`](https://github.com/PaeoniaOS/builder) & [`PaeoniaOS/docs`](https://github.com/PaeoniaOS/docs) | `Apache-2.0` | [`device.schema.json`（v1.0）设备清单规范](https://paeoniaos.com/zh/devices/manifest-schema)、[Stage 0–4 移植阶段门禁指南](https://paeoniaos.com/zh/guide/porting-guide/)、[运维与槽位恢复指南](https://paeoniaos.com/zh/ops/)及 BYOF（自带原厂固件）零远程二进制合规流程 |
| [`PaeoniaOS/core`](https://github.com/PaeoniaOS/core) | `Apache-2.0` | `early-bringup/stage1-init` 第一阶段 PID 1 路由框架（本仓在此基础上扩展 `stage1_board.h` 板级编译宏与 `jinghu` 早期模块闭包加载支持） |
| [`PaeoniaOS-Devices/xiaomi-xring-o1-bsp`](https://github.com/PaeoniaOS-Devices/xiaomi-xring-o1-bsp) | `Apache-2.0` | 玄戒 XRING O1 共用 BSP 框架与 `composer_vdi` 显示合成器（本仓新增 `profiles/xiaomi/jinghu` 平板配置，并抽离内屏默认分辨率宏以隔离手机 `1440x3200` 假设） |
| [`PaeoniaOS-Devices/xiaomi-xring-o1-kernel`](https://github.com/PaeoniaOS-Devices/xiaomi-xring-o1-kernel) | `GPL-2.0-only` | XRING O1 Linux 6.18 内核配置片段组织方式与 DTBO `Makefile` 构建框架 |
| [`PaeoniaOS/gki-sdk`](https://github.com/PaeoniaOS/gki-sdk) | `Apache-2.0` | GKI 6.18 KMI/CRC、KCFI、早期模块依赖闭包审计（用于生成 `jinghu_module_paths.inc`）与 DTBO 条目解析思路参考 |

### 4.2 小米官方开源与玄戒 O1 / Pad 7 Ultra 社区硬件参考（板级参数与外设拓扑核对）

| 参考项目 | 许可证 / 性质 | 本项目实际参考的具体内容 |
| :--- | :--- | :--- |
| [`MiCode/Xiaomi_Kernel_OpenSource`](https://github.com/MiCode/Xiaomi_Kernel_OpenSource)（分支 `dijun-v-oss` / 社区同步镜像 [`Mandi-Sa/micode-dijun-v-oss`](https://github.com/Mandi-Sa/micode-dijun-v-oss)） | `GPL-2.0-only` | 小米官方开源内核树及 `xring-dts/O1/overlay/product/pad/pad_o80` 下 O80 平板官方设备树节点定义参考 |
| [`Hi-Jiajun/xiaomi-dijun-devicetree`](https://github.com/Hi-Jiajun/xiaomi-dijun-devicetree) | 开源设备树基线 | XRING O1 多板级 DTBO 索引结构对照（辅助确认 O80 平板对应 `entry06` / `id=0x09080101`, `rev=0`） |
| [`Hi-Jiajun/xiaomi-xring-o1-kernel-modules`](https://github.com/Hi-Jiajun/xiaomi-xring-o1-kernel-modules) | `GPL-2.0-only` | XRING O1 内核驱动模块源码与 KMI 符号依赖参考 |
| [`Hi-Jiajun/xiaomi-xring-o1-user-drivers`](https://github.com/Hi-Jiajun/xiaomi-xring-o1-user-drivers) & [`Hi-Jiajun/xiaomi-xring-o1-firmware`](https://github.com/Hi-Jiajun/xiaomi-xring-o1-firmware) | `Apache-2.0` / `MIT` | 同芯用户态驱动框架与 Cirrus Logic CS35L43/CS35L45 音频功放纯源码工具链及零固件托管原则参考 |
| [`Hi-Jiajun/mt6639-wifi7-dijun`](https://github.com/Hi-Jiajun/mt6639-wifi7-dijun) | 开源硬件研究 | MT6639 Wi-Fi 7 / 蓝牙芯片在 XRING O1 平台上的固件接口与 ABI 边界参考 |
| [`ayyy7128/jinghu-linux`](https://github.com/ayyy7128/jinghu-linux) | 社区 Linux 移植 | Xiaomi Pad 7 Ultra（`jinghu`）Linux 6.18 板级外设（双路 DSI DSC OLED 面板、Goodix 触控、8 扬声器功放、Nanosic 磁吸键盘/触摸板、Hall 传感器）硬件行为交叉参考 |
| [`ayyy7128/Mu-XringO1`](https://github.com/ayyy7128/Mu-XringO1) & [`ayyy7128/O1-WoA-Drivers`](https://github.com/ayyy7128/O1-WoA-Drivers) | 社区 UEFI / 驱动研究 | `Platforms/Xiaomi/jinghuPkg` 内存映射、硬件寄存器与板级外设拓扑交叉印证 |
| [`ShizkMoon/xring-o1-unlock-analysis`](https://github.com/ShizkMoon/xring-o1-unlock-analysis) | 安全边界研究文档 | XRING O1 Bootloader 官方解锁前置要求与底层启动链不可触碰边界背景说明 |

---

## 5. 开源许可证与非官方声明

- **分目录多许可证声明**：
  - 除内核与 THP 解码头文件外，本仓库中的设备清单、BSP 板级配置、第一阶段启动扩展源码、THP 守护与单测（`early-bringup/touch-thp/src/jinghu_thp.inc`、`tests/test_jinghu_thp.c`）及校验脚本均按 **[Apache License, Version 2.0](LICENSE)** 授权发布；
  - Goodix THP 矩阵解码头文件 [`early-bringup/touch-thp/src/jinghu_thp_decode.h`](early-bringup/touch-thp/src/jinghu_thp_decode.h) 改编自 `ayyy7128/jinghu-linux`，按 **MIT License** 授权发布（文件内完整保留原许可证声明）；
  - 内核配置片段 [`configs/6.18/jinghu-o80.config`](configs/6.18/jinghu-o80.config)、Linux 6.18.67 补丁 [`patches/30-lts-61867/`](patches/30-lts-61867/) 与内核构建补丁 [`patches/xiaomi-xring-o1-kernel/`](patches/xiaomi-xring-o1-kernel/) 遵循上游内核仓库许可证，按 **[GNU General Public License v2.0 only (`GPL-2.0-only`)](LICENSE-GPL-2.0)** 授权发布。
- **非官方与无隶属声明**：本项目为独立社区开源硬件适配研究归档，**与小米（Xiaomi）、华为（Huawei）、OpenHarmony、HarmonyOS 或 PaeoniaOS 官方团队不存在商业隶属、授权或背书关系**。文中出现的芯片与终端品牌型号仅用于指明硬件兼容性目标。
