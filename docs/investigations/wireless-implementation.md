# Wireless implementation investigation (2026-12-27)

## Target chip

Pi Zero 2 W (BCM2710A1) carries a Cypress/Broadcom WLAN chip on SDIO:
early revisions use the BCM43455, newer revisions the CYW43436S
(43436s). Both need vendor firmware blobs (`brcmfmac*-sdio.bin/.txt`,
`.clm_blob`) and a regulatory database — redistribution terms are
not established, so this project does not bundle them.

## Circle (rsta2/circle, master `20bc3101`)

- Circle is a GPL-3.0 C++ bare-metal framework with its own startup,
  MMU, scheduler and a Plan 9-derived WLAN driver (`addon/wlan`,
  `ether4330.c`) plus hostap supplicant and a TCP/IP stack
  (`lib/net`). Licence is compatible with RGBtoHDMI's GPL-3.0.
- **Zero 2 W WLAN is not proven.** Circle's README support table
  lists "Raspberry Pi Zero 2 W — Tested — WLAN unknown for new
  revision". In `ether4330.c` the 43436s firmware entry is commented
  out; the `hello_wlan` sample README lists Pi 3/4/5 and Zero W only.
  Issue #313 tracks missing 43436s firmware handling.
- A full Circle port would replace RGBtoHDMI's startup, cache/MMU
  setup and single-core capture loop — unacceptable risk to capture
  timing. Porting just the WLAN driver would still need SDIO host
  ownership (shared with the FatFS EMMC driver), DMA/cache coherence
  and a supplicant, with no proven 43436s support to build on.

## Decision

Do not import Circle. Build the Wi-Fi layer as pure C behind a
`wifi_backend` interface (`src/wifi/wifi_backend.h`) so a future
backend (Circle-derived driver, or another maintained SDIO/WPA
implementation) can be linked without touching capture code. This
release links only the fail-open `none` backend. **W002 is not
passed**; no hardware Wi-Fi claim is made.

## Next steps for W002

1. Obtain a Zero 2 W and identify its WLAN chip revision
   (`brcmfmac` firmware variant) from the board marking / a Linux boot.
2. Build Circle `hello_wlan` standalone (RASPPI=3) in Docker and test
   association/DHCP on that exact revision. Record evidence.
3. Only if that passes, extract the minimal SDIO/WLAN/DHCP subset
   behind `wifi_backend` and re-audit EMMC/SDIO sharing.
