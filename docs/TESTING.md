# Testing

```bash
./scripts/test.sh   # host tests only
./scripts/build.sh  # firmware compilation (separate gate)
```

Host tests (`tests/wifi/test_wifi.c`, ASan+UBSan, `-Werror`) cover:
config parsing (valid, short password, over-long SSID, bad port/bool,
CRLF/quotes), token comparison, snapshot copy with odd pitch,
4bpp/8bpp/16bpp PNG encoding, invalid sources, screenshot state
machine (busy, timeout, success), HTTP routing/auth (401/404/405/400,
oversized request), JSON status without secrets, and the `none`
backend never claiming connection. `tests/wifi/verify_png.py` decodes
the generated PNGs with a stdlib-only decoder and checks exact pixels.

Host tests do **not** establish Wi-Fi compatibility or capture
stability. Physical acceptance is in `docs/HARDWARE-TEST.md`.
