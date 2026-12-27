# Dependencies

| Component | Version / source | Licence | Notes |
|---|---|---|---|
| RGBtoHDMI upstream | `3c315178` (hoglet67/RGBtoHDMI) | GPL-3.0 | Baseline; `master` untouched |
| lodepng | vendored in `src/lodepng.*` (upstream) | MIT | Reused for remote PNG encoding |
| TinyPngOut | vendored in `src/tiny_png_out.*` (upstream) | LGPL-2.1+ | Unused by Wi-Fi code |
| FatFS | vendored in `src/fatfs/` (upstream) | BSD-1-clause (ChaN) | Used to read `wifi.ini` |
| Circle | investigated only, **not imported** | GPL-3.0 | See investigations |
| WLAN firmware blobs | **not downloaded or bundled** | vendor terms TBD | Fetch only if a backend is proven |
| Build toolchain | gcc-arm-none-eabi 12.2.1, CMake 3.25.1 (Debian bookworm) | — | Via Docker in `scripts/build.sh` |

No external dependency is fetched at build time. No credentials or
tokens are committed.
