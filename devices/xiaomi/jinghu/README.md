**English** | [简体中文](README.zh-CN.md)

# Xiaomi Pad 7 Ultra (`jinghu`) — Stage 0 board port

This manifest describes the tablet board identified as `jinghu` / `25032RP42C`.
It is a measured board-port manifest and does not claim a PaeoniaOS boot.

- SoC: Xiaomi XRING O1
- Display: dual-DSI DSC OLED, 3200x2136, 120/90/60 Hz
- Input: Goodix touch, Nanosic keyboard/touchpad and Hall sensor
- Connectivity: MT6639 Wi-Fi/Bluetooth
- Audio: eight Cirrus amplifier nodes in the stock O80 device tree
- Private boundaries: fingerprint and active pen remain unverified

The source board reference is O80 DTBO entry 6. All stock firmware and module
files stay in the device owner's local BYOF directory and are excluded from Git.

On Xiaomi Pad 7 Ultra (`jinghu`), the target slot is slot `a` (`target_slot: "a"`), rebuilding the required LP table strictly within the existing `super` physical partition boundary. Never write `system_b` or touch GPT. The calibration fragment has only been checked offline.
