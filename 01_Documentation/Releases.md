# Versions, changelog and release notes

## Versions

- The product uses Semantic Versioning. Its one source is the root `VERSION` file, which holds the
  latest release: `0.0.0` until the first release, `0.1.0`. Change it only when cutting a release.
- Every version below `1.0.0` is a pre-release. While below 1.0.0: MINOR for new capabilities (an
  instrument driver, a decoder, a delivery target) or any breaking change, PATCH for fixes. From
  1.0.0: MAJOR for a breaking change - a delivery target, driver or decoder removed, a decoder's
  annotation or option ids changed, a platform floor raised (glibc, Windows version); MINOR for
  compatible capabilities; PATCH for fixes.
- Upstream component versions are upstream's: PulseView still reports 0.5.0 and libsigrok 0.6.0.
  They are not the product version and are not edited to match it.
- Every package carries `VERSION` and the source revision: `pulseview-<version>-<rev>-windows-x64.zip`,
  `pulseview-<version>-<rev>-linux-x64.tar.gz`, `pulseview-ddp_<version>+git<rev>_arm64.deb`; the two
  AppImages keep fixed names and state both in their `README-AppImage*.txt`. Between releases
  `<version>` is the last release, so the revision tells builds apart. `02_Tools/build/product_version.sh`
  reads and checks `VERSION`; `verify_delivery_set.sh` rejects a set with another version.
- The Debian version is `1:<version>+git<rev>`, with a pre-release hyphen turned into `~`
  (`1:0.2.0~beta.1+git...` sorts before `1:0.2.0+git...`). Epoch 1 lets apt upgrade over the
  packages built before `VERSION`, which carried the upstream `0.5.0+git...`.

## CHANGELOG.md

- Keep a Changelog: `## [Unreleased]` first, then the latest release. Sections `Added`, `Changed`,
  `Fixed`, `Removed`, only those that have entries.
- One line per change, at most 120 characters, saying what changed for the product, not how. A
  driver or decoder change starts with its name: `- hantek-dso3062l: ...`.
- Entries written before December 2026 keep their original form (month-labelled sections, several
  lines); do not rewrite them.

## Release notes

User-facing notes, in English, for a change a user can see: PulseView, sigrok-cli, drivers,
decoders, the packages and the platforms they run on. Tests, build tooling, refactoring and
internal documents get none. One Markdown file per release in `06_SoftwareDocu/release-notes/`:
`unreleased.md` for the work in progress, `<version>.md` for each release.

```markdown
# 0.1.0 - 2027-01-15

## New

- Capture analog and logic channels from a Hantek DSO-3062L.

## Improved

## Fixed
```

- The heading is `# Unreleased` until the release, then `# <version> - <date>`. Sections `New`,
  `Improved`, `Fixed`; keep the three headings, even when one is empty.
- Each entry is plain user language of at most 100 characters, with no file names, paths, code
  identifiers, or REQ/TASK ids.
- At most 10 entries per section in one release; merge related entries instead.

## Cutting a release

From a clean working tree on the release commit:

1. Pick `<x.y.z>`, SemVer and higher than `VERSION`, and write it to `VERSION`.
2. In `CHANGELOG.md`, turn `## [Unreleased]` into `## [<x.y.z>] - <today>` and add a new empty
   `## [Unreleased]` above it.
3. Rename `06_SoftwareDocu/release-notes/unreleased.md` to `<x.y.z>.md`, set its heading to
   `# <x.y.z> - <today>`, and start a new `unreleased.md` with the empty sections.
4. `bash 02_Tools/test/run_tests.sh`, commit (`release: <x.y.z>`), tag `v<x.y.z>`.
5. Build the delivery set from that commit with `02_Tools/build/build_delivery_set.ps1`. It is a
   release only once `02_Tools/build/verify_delivery_set.sh` has written a valid five-row
   `SHA256SUMS` (`07_Delivery/README.md`).
6. Copy the release notes into `07_Delivery/RELEASE-NOTES.md`. Pushing the tag and publishing the
   packages need the owner's explicit approval.
