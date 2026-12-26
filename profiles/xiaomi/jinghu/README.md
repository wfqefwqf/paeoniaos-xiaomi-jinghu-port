**English** | [简体中文](README.zh-CN.md)

# Board Profile: Xiaomi Pad 7 Ultra (`jinghu`)

This tablet profile consumes the shared XRING O1 adapters while keeping O80
display, audio, touch and keyboard parameters separate from the `dijun` phone.

- Board parameters: [`board.conf`](board.conf)
- Hardware matrix: [`HARDWARE.md`](HARDWARE.md)
- Canonical manifest: [`PaeoniaOS/devices/devices/xiaomi/jinghu/`](https://github.com/PaeoniaOS/devices/tree/main/devices/xiaomi/jinghu)
- O80 DTBO source: `boards/xiaomi/jinghu/entry06_id09080101_rev0.dts` (generated locally from BYOF `dtbo_a.img` via `scripts/extract_jinghu_dts.py`, not hosted in Git)

The profile remains Stage 0 until a PaeoniaOS image passes the tablet's ABI,
display, input, networking and rollback gates.
