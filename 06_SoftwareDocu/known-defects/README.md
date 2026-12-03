# Known defects

The defects found in the three upstream libraries and applications while they
were adopted into AEGIS (2026-12-02), one table per project, one row per
defect:

- [libsigrok.md](libsigrok.md) - `SR-` rows
- [libsigrokdecode.md](libsigrokdecode.md) - `SRD-` rows
- [pulseview.md](pulseview.md) - `PV-` rows

Each row's Evidence column says whether the defect is still there: a row
marked `gone (<commit>)` was fixed by that commit, every other row is open.
The most serious rows of each table were fixed before the migration baseline
was frozen; the rest are part of the behavior that baseline records. A fix
made later marks its row `gone (<commit>)` in the same commit, and changes the
golden files it affects with it.
