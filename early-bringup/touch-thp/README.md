# Goodix GT7997F THP Multi-Touch Bring-up (`jinghu` / `O80`)

This directory contains the standalone, zero-binary userspace THP (Touch Host Processing) decoder, runtime worker fragment, and ASan/UBSan host test suite for the **Xiaomi Pad 7 Ultra** (`jinghu` / `O80`) Goodix GT7997F touch controller (`51x76` mutual-capacitance matrix, `3200x2136` landscape).

## Files

- `src/jinghu_thp_decode.h` (MIT, adapted from `ayyy7128/jinghu-linux`): row-median common-mode noise rejection, 15-frame baseline calibration, 10-slot greedy nearest-neighbor tracking, and `3200x2136` landscape coordinate mapping (`swap_xy=0, invert_x=0, invert_y=1`).
- `src/jinghu_thp.inc` (Apache-2.0): dynamic `goodix_ts` input probing, `/dev/xiaomi-touch` mmap + `POLLPRI` ring reader, `/dev/uinput` MT-B publisher, `120Hz` active scan rate trigger, and three-layer suspend/resume recovery (backlight `0 -> >0` transition re-arm, frame-stall fallback re-arm, and post-resume baseline-shift saturation recovery). Never logs touch coordinates or user input.
- `tests/test_jinghu_thp.c` (Apache-2.0): pure host unit test covering packet bounds, four corners, row-banding noise rejection, debounce, 10-finger tracking, brightness parsing, and saturation detection.

## Hardware Findings (`a03c221cf048`, Slot A)

- Stock `goodix_core_jinghu.ko` initializes `sync_mode = DIFF_AUTO_SYNC (3)`, which stalls THP raw frames until touch and poisons baseline calibration. Switching `sync_mode` to `NO_SYNC (0)` and writing `120Hz` to `/sys/devices/platform/goodix_ts.0/debug_log` yields steady `120 Hz` raw frames (`invalid=0`) and clean idle noise (`maxp ~27..42`).
- Kernel `goodix_resume_suspend()` power-cycles the touch IC on `DRM_PANEL_EVENT_BLANK`/`UNBLANK` without resetting `enable_touch_raw` back to `0`. Tracking `/sys/class/backlight/panel0-backlight/actual_brightness` (`0 -> >0`) and re-issuing `enable_touch_raw=1`, `120Hz`, and `thp_reset()` restores clean touch across repeated screen off/on cycles (`restarts=3, rearm=1`).

## Run Host Unit Test

```bash
gcc -O1 -Wall -Wextra -Werror -fsanitize=address,undefined \
  -fno-omit-frame-pointer -no-pie \
  -Iearly-bringup/touch-thp/src \
  early-bringup/touch-thp/tests/test_jinghu_thp.c \
  -o /tmp/test_jinghu_thp && /tmp/test_jinghu_thp && rm -f /tmp/test_jinghu_thp
```
