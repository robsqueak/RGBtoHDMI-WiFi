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
(2.6 MB). Wi-Fi release build at `c29dbf97`: `kernelrpi.img`
`99fe642d919260ef731ed3328c1bffaba2b93343ea8590fe756bb1b1ad09eea8`,
`kernelrpiA.img` `eb735c7c501241674800b760483e5e084c00c393b388e4c541f953a453386640`
(kernels embed `20261227 c29dbf97`). Binary equivalence with official
upstream releases was not claimed.
