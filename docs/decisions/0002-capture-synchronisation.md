# 0002 — Capture synchronisation for remote screenshots

Status: accepted (2026-12-27).

The existing SD screenshot reads `capinfo->fb` from OSD handlers
after `rgb_to_fb()` returns. The remote pipeline follows the same
rule: `wifi_service_poll_between_frames()` runs only after
`rgb_to_fb()` returns and before the next capture starts, copies the
frame into an owned snapshot honouring `pitch`, then encodes PNG
with lodepng. One outstanding request; a second is 409. Requests
time out after 2000 ms. Remote PNGs are 1:1 captured pixels (no
HDMI scaling/overscan padding, unlike the SD screenshot).
