**English** | [简体中文](HARDWARE.zh-CN.md)

# Xiaomi Pad 7 Ultra (`jinghu`) hardware matrix

This matrix records board facts measured from the stock tablet and the O80
device-tree reference. `Source-only` means that PaeoniaOS has not yet built or
boot-tested the path on `jinghu`.

| Subsystem | Stock board evidence | PaeoniaOS status |
| --- | --- | --- |
| SoC / memory | XRING O1, 12 GiB, ten CPU cores | Shared O1 layer, Stage 0 |
| Display | Dual DSI DSC OLED, 1600x2136 per link, 3200x2136 total, 60/90/120 Hz | Verified (`a03c221cf048`, 120 Hz scanout) |
| GPU | Immortalis-G925 MC16, stock `mali_kbase.ko` | Mali Hybris + Vulkan verified (`permissive-diagnostic`); PanVK fallback planned |
| Touch | `xiaomi-touch-jinghu`, Goodix GT7997F, `51x76` THP / `3200x2136` landscape | Verified (`a03c221cf048`, 120 Hz THP + blank/unblank auto-recalibration) |
| Keyboard | Nanosic magnetic keyboard and touchpad | Source-only |
| Audio | Eight CS35L43/CS35L45 amplifier nodes | Source-only |
| Wireless | MT6639 Wi-Fi/Bluetooth | Stock firmware and ABI required |
| Power | MCA battery and charging stack, Hall sensor, USB-C | Source-only |
| Fingerprint / pen | Private MITEE and BLE protocols | Unverified |

The tablet profile deliberately excludes the phone-only modem, 1440x3200 panel,
640 dpi and two-speaker assumptions from `dijun`.
