# 0001 — Wireless architecture: backend interface, no Circle import

Status: accepted (2026-12-27).

Context: Circle is the leading bare-metal WLAN candidate but has no
proven Pi Zero 2 W WLAN support (see investigations). Importing its
C++ runtime would endanger capture determinism.

Decision: pure-C `src/wifi/` modules behind a `wifi_backend`
interface; link only a fail-open `none` backend this release. The
HTTP handler and screenshot pipeline are transport-independent and
host-tested, so a future backend only needs to supply association,
DHCP and a socket transport.

Consequences: no Wi-Fi on hardware yet (W002/W004 gates open);
capture behaviour is provably unchanged when networking is disabled
or the backend is unsupported.
