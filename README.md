**English** | [简体中文](README.zh-CN.md)

# PaeoniaOS Board Port Consolidation for Xiaomi Pad 7 Ultra (`jinghu` / `O80`)

> [!WARNING]
> **WORK IN PROGRESS (EARLY BRING-UP ARCHIVE) — NOT FOR DAILY USE!**
>
> - **Experimental Bring-up Milestone (`8fc02886bd19`, Slot A, `permissive-diagnostic`, persistent `o80_data_a`)**: Real-hardware diagnostic bring-up on **Xiaomi Pad 7 Ultra** (codename `jinghu`, project `O80`, model `25032RP42C`, SoC `Xiaomi XRING O1`) has verified standalone unplugged boot (after a 3-second optional ACM handshake window), `3200x2136` dual-DSI `120 Hz` display scanout, Goodix GT7997F `120 Hz` THP multi-touch (including screen off/on auto re-calibration), HUKS SA 3510 / WMS / SceneBoard readiness, offline OOBE completion into the SceneBoard desktop, **`hdcd` USB debugging** (dedicated `g1` `12d1:5000` + `WINUSB`/`os_desc` + `ffs.hdc` gadget handoff with live `hdc shell` / `hilog`), and **persistent `/data`** (`4512 MiB` `ext4+verity+journal` `o80_data_a` inside the existing `super` partition, preserving OOBE completion and user settings across cold reboots without touching physical `userdata`).
> - **Not Daily-Usable / Not Stage-Complete**: Enforcing SELinux, Wi-Fi/Bluetooth (MT6639), 8-speaker audio, camera, active pen, fingerprint, and deep sleep are **not** yet verified.
> - **Strict Hardware & Partition Safety Boundaries**:
>   1. **Never** modify GPT or physical partition tables, and never touch `xloader`, `bl2`, `bl31`, `uefi`, `tee`, or `pvmfw` bootchain partitions.
>   2. **Never** write `system_b`, and **never** erase or format `userdata` or factory calibration partitions (`persist`, `nvram`, `nvdata`, `nvcfg`, `protect_*`).

---

## 1. Scope & Compliance Policy

This repository consolidates the `jinghu`-specific open-source porting artifacts into a single standalone Git repository while **strictly preserving the exact directory naming and hierarchy mandated by official PaeoniaOS repositories**:

- **Zero Third-Party Full Repo Copies**: Upstream repositories are never vendored; modifications to tracked upstream files are shipped solely as minimal unified diffs under `patches/`.
- **Zero Commercial Files & Zero Binaries**: Strictly enforces `zero_remote_blobs: true` and `scripts/check_hygiene.py` — **no Huawei or Xiaomi commercial packages, proprietary firmware, `.ko` kernel modules, `.so` libraries, `.hap` packages, or `.img` / `.erofs` partition images** are hosted.
- **Script-Generated Local DTS (No Vendor Full DTS Hosted)**: To avoid copyright issues around decompiled vendor DeviceTree sources, `boards/xiaomi/jinghu/entry06_id09080101_rev0.dts` is excluded via `.gitignore` and generated locally from the device owner's read-only BYOF `dtbo_a.img` backup using [`scripts/extract_jinghu_dts.py`](scripts/extract_jinghu_dts.py).

---

## 2. Directory Layout & Official Repository Mapping

| Consolidated Path | Target Official Repository | Base Commit | Description |
| :--- | :--- | :--- | :--- |
| [`devices/xiaomi/jinghu/`](devices/xiaomi/jinghu/) | [`PaeoniaOS/devices`](https://github.com/PaeoniaOS/devices) | `7d7e351` | Standard 5-file device manifest entry validated against `device.schema.json` (Draft 2020-12, v1.0) |
| [`profiles/xiaomi/jinghu/`](profiles/xiaomi/jinghu/) | [`PaeoniaOS-Devices/xiaomi-xring-o1-bsp`](https://github.com/PaeoniaOS-Devices/xiaomi-xring-o1-bsp) | `48ab5e0` | O80 tablet `board.conf` (`3200x2136` dual-DSI OLED, 8 speakers, Goodix `21360x32000` touch), `HARDWARE*.md`, read-only calibration fstab, offline OOBE page pruning (`oobe/oobe_page.json`), and tablet SceneBoard optional SA allowlist (`sceneboard/sceneboard_optional_sa.list`) |
| [`common/display-vdi/.../xring_panel_defaults.h`](common/display-vdi/src/composer_vdi/xring_panel_defaults.h) + [`patches/xiaomi-xring-o1-bsp/`](patches/xiaomi-xring-o1-bsp/) | [`PaeoniaOS-Devices/xiaomi-xring-o1-bsp`](https://github.com/PaeoniaOS-Devices/xiaomi-xring-o1-bsp) | `48ab5e0` | `BOARD=xiaomi/jinghu` Makefile hook, `PAEONIA_BOARD_JINGHU` `3200x2136` panel defaults, and phone AOD/fingerprint/O2S backlight LUT constant isolation |
| [`early-bringup/stage1-init/`](early-bringup/stage1-init/) + [`patches/paeonia-core/`](patches/paeonia-core/) | [`PaeoniaOS/core`](https://github.com/PaeoniaOS/core) | `295240f` | Board & default Slot-A macro header (`stage1_board.h`), multi-revision O80 HWID & early `vendor_boot` module loader (`jinghu_modules.inc`), path generator, persistent `o80_data_a` ext4+verity builder (`make_o80_data.py`), build script, and unit test |
| [`early-bringup/touch-thp/`](early-bringup/touch-thp/) | Board Bring-up (Apache-2.0 / MIT) | — | Standalone Goodix GT7997F THP `51x76 -> 3200x2136` decoder, `120 Hz` + blank/unblank auto-recalibration worker (`jinghu_thp.inc`), and ASan/UBSan host unit tests |
| [`configs/6.18/jinghu-o80.config`](configs/6.18/jinghu-o80.config) + [`boards/xiaomi/jinghu/`](boards/xiaomi/jinghu/) + [`patches/30-lts-61867/`](patches/30-lts-61867/) + [`patches/xiaomi-xring-o1-kernel/`](patches/xiaomi-xring-o1-kernel/) | [`PaeoniaOS-Devices/xiaomi-xring-o1-kernel`](https://github.com/PaeoniaOS-Devices/xiaomi-xring-o1-kernel) | `ce4dc4f` | Linux 6.18 O80 config fragment (`GPL-2.0-only`), local DTBO input docs, 6.18.67 `0014`/`0015` coredump/ashmem patches, `jinghu-dtbo` Makefile target, and `/dev/dec` `0666` mode patch |
| [`scripts/`](scripts/) | Local Tooling | — | `extract_jinghu_dts.py` (BYOF DTBO entry 6 extractor/decompiler), `validate_registry.py`, and `check_hygiene.py` |

---

## 3. Local DTS Generation & Validation

### 3.1 Generate O80 DTS Locally from BYOF `dtbo_a.img`

Keep your own read-only `dtbo_a.img` backup **outside** this Git repository and run in a Linux / WSL environment with `dtc` (`device-tree-compiler`) installed:

```bash
# Inspect and verify O80 DTBO entry 6 header (id=0x09080101, rev=0) without writing files:
python3 scripts/extract_jinghu_dts.py --dtbo-img /path/outside/repo/dtbo_a.img --info-only

# Decompile entry 6 locally to boards/xiaomi/jinghu/entry06_id09080101_rev0.dts (gitignored):
python3 scripts/extract_jinghu_dts.py --dtbo-img /path/outside/repo/dtbo_a.img
```

### 3.2 Run Registry Schema & Hygiene Gates

```bash
# 1. Zero-dependency registry layout and required-field check
python3 scripts/validate_registry.py

# 2. Full Draft 2020-12 JSON Schema validation (when PaeoniaOS/builder is installed)
paeonia-builder validate-device devices/xiaomi/jinghu/device.yaml --json

# 3. Zero-binary, zero-secret, and DCO 1.1 hygiene gate
python3 scripts/check_hygiene.py
```

---

## 4. Reference Projects & Acknowledgements

### 4.1 PaeoniaOS Official Framework & Shared XRING O1 Repositories

| Project | License | Referenced / Consumed Scope |
| :--- | :--- | :--- |
| [`PaeoniaOS/devices`](https://github.com/PaeoniaOS/devices) | `Apache-2.0` | `devices/<vendor>/<codename>/` 5-file registry layout, registry validator, hygiene gate script, and sibling `dijun` manifest structure |
| [`PaeoniaOS/builder`](https://github.com/PaeoniaOS/builder) & [`PaeoniaOS/docs`](https://github.com/PaeoniaOS/docs) | `Apache-2.0` | [`device.schema.json` (v1.0) manifest specification](https://paeoniaos.com/zh/devices/manifest-schema), [Stage 0–4 porting gates](https://paeoniaos.com/zh/guide/porting-guide/), [ops & recovery guidelines](https://paeoniaos.com/zh/ops/), and BYOF zero-remote-blob workflow |
| [`PaeoniaOS/core`](https://github.com/PaeoniaOS/core) | `Apache-2.0` | `early-bringup/stage1-init` first-stage PID 1 router baseline extended with compile-time `jinghu` board hooks and early module closure loader |
| [`PaeoniaOS-Devices/xiaomi-xring-o1-bsp`](https://github.com/PaeoniaOS-Devices/xiaomi-xring-o1-bsp) | `Apache-2.0` | Shared XRING O1 BSP architecture and `composer_vdi` display composer baseline (`profiles/xiaomi/jinghu` and internal panel default resolution macro) |
| [`PaeoniaOS-Devices/xiaomi-xring-o1-kernel`](https://github.com/PaeoniaOS-Devices/xiaomi-xring-o1-kernel) | `GPL-2.0-only` | XRING O1 Linux 6.18 kernel config fragment layout and DTBO Makefile build target baseline |
| [`PaeoniaOS/gki-sdk`](https://github.com/PaeoniaOS/gki-sdk) | `Apache-2.0` | GKI 6.18 KMI/CRC, KCFI, early module dependency closure auditing, and DTBO table inspection tooling |

### 4.2 Xiaomi Open-Source Kernel & XRING O1 / Pad 7 Ultra Community Hardware References

| Project | License / Nature | Referenced Scope |
| :--- | :--- | :--- |
| [`MiCode/Xiaomi_Kernel_OpenSource`](https://github.com/MiCode/Xiaomi_Kernel_OpenSource) (`dijun-v-oss` branch / mirror [`Mandi-Sa/micode-dijun-v-oss`](https://github.com/Mandi-Sa/micode-dijun-v-oss)) | `GPL-2.0-only` | Official Xiaomi open-source kernel tree and `xring-dts/O1/overlay/product/pad/pad_o80` O80 tablet device-tree node definitions |
| [`Hi-Jiajun/xiaomi-dijun-devicetree`](https://github.com/Hi-Jiajun/xiaomi-dijun-devicetree) | Open-source DT baseline | XRING O1 multi-board DTBO entry layout comparison (confirming O80 tablet maps to `entry06` / `id=0x09080101`, `rev=0`) |
| [`Hi-Jiajun/xiaomi-xring-o1-kernel-modules`](https://github.com/Hi-Jiajun/xiaomi-xring-o1-kernel-modules) | `GPL-2.0-only` | XRING O1 OS-neutral kernel driver module sources and KMI symbol references |
| [`Hi-Jiajun/xiaomi-xring-o1-user-drivers`](https://github.com/Hi-Jiajun/xiaomi-xring-o1-user-drivers) & [`Hi-Jiajun/xiaomi-xring-o1-firmware`](https://github.com/Hi-Jiajun/xiaomi-xring-o1-firmware) | `Apache-2.0` / `MIT` | Shared XRING O1 userspace driver references and Cirrus Logic CS35L43/CS35L45 amplifier topology & zero-firmware-hosting conventions |
| [`Hi-Jiajun/mt6639-wifi7-dijun`](https://github.com/Hi-Jiajun/mt6639-wifi7-dijun) | Hardware research | MT6639 Wi-Fi 7 / Bluetooth firmware interface and ABI boundary reference on XRING O1 |
| [`ayyy7128/jinghu-linux`](https://github.com/ayyy7128/jinghu-linux) | Community Linux port | Xiaomi Pad 7 Ultra (`jinghu`) Linux 6.18 peripheral cross-reference (dual-DSI DSC OLED panel, Goodix touch, 8-speaker amplifiers, Nanosic magnetic keyboard/touchpad, Hall sensor) |
| [`ayyy7128/Mu-XringO1`](https://github.com/ayyy7128/Mu-XringO1) & [`ayyy7128/O1-WoA-Drivers`](https://github.com/ayyy7128/O1-WoA-Drivers) | Community UEFI / driver research | `Platforms/Xiaomi/jinghuPkg` memory map, registers, and board peripheral topology cross-check |
| [`ShizkMoon/xring-o1-unlock-analysis`](https://github.com/ShizkMoon/xring-o1-unlock-analysis) | Security boundary notes | XRING O1 official bootloader unlock prerequisites and untouched bootchain security background |

---

## 5. License & Non-Affiliation

- **Multi-License Notice by Directory**:
  - Declarative device manifests, BSP profiles, first-stage bring-up hooks, THP worker/tests (`early-bringup/touch-thp/src/jinghu_thp.inc`, `tests/test_jinghu_thp.c`), and validation/extraction scripts are licensed under the **[Apache License, Version 2.0](LICENSE)**.
  - The Goodix THP decoder header [`early-bringup/touch-thp/src/jinghu_thp_decode.h`](early-bringup/touch-thp/src/jinghu_thp_decode.h) is adapted from `ayyy7128/jinghu-linux` under the **MIT License** (full license notice retained in-file).
  - The Linux kernel config fragment [`configs/6.18/jinghu-o80.config`](configs/6.18/jinghu-o80.config), Linux 6.18.67 patches [`patches/30-lts-61867/`](patches/30-lts-61867/), and kernel upstream patch [`patches/xiaomi-xring-o1-kernel/`](patches/xiaomi-xring-o1-kernel/) are licensed under the **[GNU General Public License v2.0 only (`GPL-2.0-only`)](LICENSE-GPL-2.0)**.
- **Non-Affiliation**: This is an independent community hardware adaptation archive and is **not affiliated with, endorsed by, or sponsored by Xiaomi, Huawei, OpenHarmony, HarmonyOS, or the official PaeoniaOS team**. Product and silicon names are used strictly for hardware compatibility identification.
