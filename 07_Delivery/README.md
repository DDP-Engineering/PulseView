# Delivery

Release candidates, package records, and delivery documentation. A supported
release contains exactly these five package targets from one product version
(the root `VERSION`) and one source revision:

| Target | Artifact |
|---|---|
| Windows x86_64 | `pulseview-<version>-<rev>-windows-x64.zip` |
| Linux x86_64, portable | `PulseView-x86_64.AppImage` |
| Linux x86_64, thin | `pulseview-<version>-<rev>-linux-x64.tar.gz` |
| Raspberry Pi 4/5 aarch64, portable | `PulseView-aarch64.AppImage` |
| Raspberry Pi 4/5 arm64, installed | `pulseview-ddp_<version>+git<rev>_arm64.deb` |

The AppImages state their version and revision in `README-AppImage*.txt`.
Packages built before `VERSION` existed are named by date and carry the upstream
PulseView version (`pulseview-20260831-66540df-*`, `pulseview-ddp_0.5.0+git...`).

`SHA256SUMS` is the release-completeness record. It covers exactly those five
files and is written only by `02_Tools/build/verify_delivery_set.sh` after it
rejects missing, duplicate, mixed-version, mixed-revision, empty, or
hash-invalid packages.
The package-specific READMEs, individual `.sha256` files, and shared
`60-sigrok-instruments.rules` are supporting records, not additional targets.

Use `02_Tools/build/build_delivery_set.ps1` from Windows PowerShell to build and
verify the complete matrix. A directory without a valid five-row `SHA256SUMS`
is a candidate collection, not a completed release.
