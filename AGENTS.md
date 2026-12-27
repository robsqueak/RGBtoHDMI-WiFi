# AGENTS.md — RGBtoHDMI-WiFi

Wi-Fi screenshot facility for the RGBtoHDMI bare-metal firmware.
Target: Amiga 500 direct/non-CPLD adapter, Raspberry Pi Zero 2 W.
Upstream: https://github.com/hoglet67/RGBtoHDMI (GPL-3.0).
Fork: https://github.com/robsqueak/RGBtoHDMI-WiFi. Development branch:
`feature/wifi-screenshot`. Keep `master` untouched; never push to upstream.

## Rules

- Preserve capture behaviour above all: no changes to capture timing,
  sampling, HDMI configuration or `capture_line_*` code for networking.
- Wi-Fi code lives in `src/wifi/` (pure C, no C++). It is only called
  from `rgb_to_hdmi_main()` — `wifi_service_init()` before the first
  capture and `wifi_service_poll_between_frames()` after `rgb_to_fb()`
  returns. Never call it from capture, interrupt or VideoCore paths.
- No WLAN driver is linked in this release. `wifi_backend_none` reports
  `WIFI_BACKEND_UNSUPPORTED`; networking stays off and capture is
  unaffected. Do not claim Wi-Fi works on hardware until a real backend
  is linked and physically tested.
- Never commit real Wi-Fi credentials, tokens or a real `wifi.ini`.
  `wifi.ini.example` is the only template. Never log passwords/tokens.
- Build with `./scripts/build.sh` (Docker, detached worktree; builds
  `kernelrpi.img` GPU and `kernelrpiA.img` ARM). Test with
  `./scripts/test.sh` (host, ASan/UBSan + independent PNG decode).
- Do not program physical hardware. Hardware acceptance is Rob's job;
  see `docs/HARDWARE-TEST.md`.

## Status (2026-12-27)

- W001 baseline: PASS — both variants build in Docker at `10806799`.
- W002 standalone wireless validation: NOT PASSED — Circle's own
  README lists Pi Zero 2 W WLAN as "unknown for new revision" and its
  driver table comments out the 43436s entry. See
  `docs/investigations/wireless-implementation.md`.
- W003/W005 (config, screenshot pipeline, HTTP handler): implemented
  and host-tested; firmware-compiled in both variants. Transport is
  not yet integrated because no WLAN backend exists.
- Current release is experimental, labelled W001-W003, not W006.
  See `docs/VERSION-REGISTER.md`.
