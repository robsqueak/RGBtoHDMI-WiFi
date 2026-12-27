# RGBtoHDMI Wi-Fi screenshot project

Status: investigation only; no working firmware yet.

Target: Amiga 500 direct/non-CPLD adapter, Raspberry Pi Zero 2 W. Preserve stock HDMI capture and timing. Master remains upstream baseline.

## Acceptance criteria
- Boot from a spare SD card with original configuration; HDMI works with networking disabled, unavailable or disconnected.
- Join 2.4 GHz WPA2 network, obtain DHCP address, expose it locally.
- Authenticated LAN HTTP screenshot request captures a fresh complete frame and returns a valid PNG; no stale image or partial frame. No Internet exposure.
- Compare image fidelity and capture stability with baseline, including interlace, mode changes and repeated requests.
- Keep credentials in local SD configuration, never commit them to this public repository.

## Engineering gates
1. Reproduce stock ARM and VideoCore build; record exact upstream commit, tools and hashes.
2. Evaluate Circle standalone WLAN sample on Zero 2 W; pin dependency and verify board/chip support, firmware licensing and SDIO requirements.
3. Audit RGBtoHDMI startup, interrupt ownership, MMU/cache, timers, SD host, mailbox and ARM/GPU capture paths before choosing integration architecture. Do not assume unused cores are available or Circle can be linked unchanged.
4. Integrate WLAN with bounded work and fail-open behavior; compare HDMI against baseline before adding screenshots.
5. Audit existing PNG and screenshot routines; arrange capture at safe frame boundary, copy to owned buffer, encode outside capture critical section; serialize requests and bound memory/time.
6. Add HTTP endpoint and browser UI; document install, rollback and test results.

No build or hardware acceptance may be claimed without evidence. Live streaming is out of scope for first release.
