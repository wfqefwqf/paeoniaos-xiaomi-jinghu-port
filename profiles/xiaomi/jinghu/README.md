**English** | [简体中文](README.zh-CN.md)

# Board Profile: Xiaomi Pad 7 Ultra (`jinghu`)

This tablet profile consumes the shared XRING O1 adapters while keeping O80
display, audio, touch and keyboard parameters separate from the `dijun` phone.

- Board parameters: [`board.conf`](board.conf)
- Hardware matrix: [`HARDWARE.md`](HARDWARE.md)
- Offline OOBE page pruning: [`oobe/oobe_page.json`](oobe/oobe_page.json)
- Tablet SceneBoard optional SA allowlist: [`sceneboard/sceneboard_optional_sa.list`](sceneboard/sceneboard_optional_sa.list)
- Canonical manifest: [`PaeoniaOS/devices/devices/xiaomi/jinghu/`](https://github.com/PaeoniaOS/devices/tree/main/devices/xiaomi/jinghu)
- O80 DTBO source: `xring-o1-kernel/boards/xiaomi/jinghu/entry06_id09080101_rev0.dts`

The profile remains Stage 0 until a PaeoniaOS image passes the tablet's ABI,
display, input, networking and rollback gates.
