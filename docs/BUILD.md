# Build

```bash
./scripts/build.sh        # both variants (Docker, detached worktree)
./scripts/build.sh rpi    # GPU capture -> kernelrpi.img
./scripts/build.sh rpiA   # ARM capture -> kernelrpiA.img
```

Output: `build/<date>-<short-sha>/` with kernels, `SHA256SUMS` and
`BUILD-MANIFEST.txt`. The build uses a detached git worktree at HEAD,
so commit first — uncommitted changes are not built. Host toolchain
fallback: `BUILD_IN_DOCKER=0 ./scripts/build.sh`.

Baseline evidence (2026-12-27): at `10806799`, `kernelrpiA.img`
SHA-256 `7c396268b2ef2e801443fc834b590f0eab137236b6ad098bc9f5dcf6c4a67844`
(2.6 MB). With Wi-Fi code at `376b4908`: `kernelrpi.img`
`8de5a3861854935f7d736f912cd069f2a27967d14fc6e00001206c10a33490a3`,
`kernelrpiA.img` `8f4f688d52273b3ba3aa2ec95b0a0fe68f62c10830845169741aa8d90d19b86b`.
Binary equivalence with official upstream releases was not claimed.
