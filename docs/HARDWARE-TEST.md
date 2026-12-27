# Hardware acceptance procedure — RGBtoHDMI-WiFi W001-W003 experimental

Target: Amiga 500, direct/non-CPLD adapter, Raspberry Pi Zero 2 W.
This release links **no WLAN driver** (backend `none`, unsupported).
The tests below therefore verify that capture is unaffected and that
the Wi-Fi subsystem fails open. Wi-Fi association and network
screenshot retrieval are expected to be **absent** in this release —
do not mark them pass. They become testable only after a real backend
is linked (W002/W004).

## 0. Backup
Copy your existing SD card image / keep the original card untouched.
Use a spare card for this release.

## 1. Baseline (original firmware)
1. Boot the original firmware. Confirm HDMI output, OSD, and record
   resolution / capture mode from the OSD.
2. Note the kernel filename in `config.txt` (`kernelrpi.img` GPU or
   `kernelrpiA.img` ARM via `configA.txt`).

## 2. Experimental firmware, no wifi.ini
1. Install the upgrade package (replace only `kernelrpi.img` /
   `kernelrpiA.img` as appropriate; keep your `config.txt`).
2. Boot. PASS: HDMI output identical to baseline; OSD works; no
   sparkle, corruption, sync loss or geometry change. UART log (if
   connected) shows `Wi-Fi: no wifi.ini, networking disabled`.

## 3. Experimental firmware, wifi.ini enabled
1. Copy `wifi.ini.example` to the SD root as `wifi.ini`, set
   `enabled=1` with your SSID/password and a token of 8+ chars.
2. Boot. PASS: HDMI output continues normally. UART log shows
   `Wi-Fi: config ok ... backend 'none' is unsupported; capture only`.
   No IP address is expected in this release.

## 4. Failure handling
1. Boot with a `wifi.ini` containing a wrong password / short token.
   PASS: HDMI continues; log shows `wifi.ini invalid, networking disabled`.
2. Run 30 minutes with the Amiga displaying Workbench and a demo.
   PASS: no lockups, corruption or degradation vs baseline.

## 5. Evidence to return
UART log (115200) from boot, photos of HDMI output, and the exact
kernel SHA-256 used. Report any capture regression immediately —
that blocks all further Wi-Fi work.
