# Architecture (verified from source, 2026-12-27)

Baseline: upstream `3c315178` (fork HEAD `10806799` adds only
`docs/WIFI-PROJECT.md`). All references are to `src/` at that commit.

## Boot and cores

- `armc-start.S` `_start` copies vectors, sets per-mode stacks, reads
  the MIDR and maps it in `_read_hardware_id`: Pi Zero 2 W (0xD030)
  is detected as `_RPI3` with peripheral base `0x3F000000`
  (`rpi-base.h`). It enters SVC mode with IRQs/FIQs inhibited.
- `kernel_main()` (`rgb_to_hdmi.c:3769`) allocates the framebuffer via
  the mailbox property interface, enables MMU/L1 caches
  (`enable_MMU_and_IDCaches`), then for hardware >= `_RPI2` starts
  core 1 via `_init_core` (multicore builds) and cores 2–3 via
  `_spin_core` (a `wfe` loop). Core 1's `run_core` (`rgb_to_fb.S:2431`)
  only runs `cga_process_artifact` when `start_core_1_code` is set.
  **Cores 1–3 are therefore not free general-purpose CPUs.**
- `rgb_to_hdmi_main()` is a single `while(1)` loop on core 0. Each
  iteration calls `rgb_to_fb(capinfo, flags)`, which blocks while
  capturing. The only safe hook for non-capture work is between
  `rgb_to_fb()` calls — this is where the Wi-Fi service polls.

## Capture: ARM vs GPU

- `toolchain-arm-none-eabi-rpiA.cmake` defines `USE_ARM_CAPTURE`
  (`kernelrpiA.img`, `configA.txt`); the default `rpi` toolchain
  builds `kernelrpi.img` (`config.txt`) and starts the VideoCore
  capture code via `start_vc()` (`rgb_to_hdmi.c:3259`). The
  `Use_ARM_Capture.bat` script warns "GPU capture is preferred".
  Both variants share `CMakeLists.txt`, so Wi-Fi code compiles into
  both; the service hook is in the common main loop.
- Capture timing is driven by the sampling clock (PLLA/PLLC/PLLD
  programming in `rgb_to_hdmi.c`) and by `rgb_to_fb` polling sync
  inputs. Only the VSYNC IRQ (IRQ 48, `VSYNCINT 16`) is enabled
  (`rgb_to_hdmi.c:1766`); `arm-exception.c` handlers are minimal.
  Networking must not add interrupts or touch these clocks.

## Framebuffer and screenshots

- `capture_info_t` (`defs.h:218`): `fb`, `pitch` (bytes/row),
  `width`, `height`, `sizex2`, `bpp` (4/8/16). Multi-buffering up to
  `NBUFFERS` (4) with vsync page flipping (`defs.h:37-44`).
- The existing SD screenshot (`capture_screenshot`, `filesystem.c:386`)
  is called from OSD handlers after a capture call returns, and
  `generate_png()` (lodepng, `filesystem.c:28`) reads `capinfo->fb`
  directly, applying h/v scaling, overscan padding and the current
  palette via `osd_get_palette()`. This confirms the between-frames
  snapshot pattern. The remote pipeline (`src/wifi/wifi_screenshot.c`)
  reuses lodepng but copies the frame first (pitch-honouring) and
  encodes 1:1 pixels without scaling.
- SD access is FatFS over the EMMC/SDHCI host (`fatfs/sdcard.c`,
  base `0x300000`). The Wi-Fi SDIO radio shares this host controller
  family on the Pi — a further reason a WLAN backend must be
  integrated carefully, not bolted on. `wifi.ini` is read once at
  boot via the existing `file_load()` (which mounts/unmounts FatFS).

## Wi-Fi integration (this release)

`src/wifi/`: `wifi_config` (INI parser), `wifi_backend` (interface +
`none` backend), `wifi_screenshot` (snapshot + PNG + state machine),
`wifi_http` (transport-independent request handler), `wifi_service`
(firmware glue). No C++, no new interrupts, no clock changes, no
capture-path changes. See `docs/decisions/`.
