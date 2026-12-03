# Migration Baseline Plan

Proposed work: capture what PulseView, libsigrok and libsigrokdecode do today
as functional tests, so that the same tests, or tests generated from the same
data, can be run against the migrated stack. A migration then counts as
successful when the baseline passes, or when every difference from it is an
intended, recorded change.

Status: proposal. The known defects were fixed first (see Decisions); the
test layers are not started. The migration target is not chosen yet:
[Stack_Modernization_Assessment.md](Stack_Modernization_Assessment.md)
recommends option A (Qt 6 in place) and keeps B (new GUI on the same engine)
and C (rewrite) open. This plan is meant to hold for all three.

## Principle: the test data is the contract, the runner is replaceable

A test that calls an internal function (`atk_dl16_pwm()`,
`pv::data::DecodeSignal`) breaks as soon as the code it calls is restructured,
which is exactly what a migration does. The baseline therefore tests at the
boundaries that a migration has to keep, and stores what it checks as data
files that do not depend on the implementation:

- **Inputs:** captures (`.sr`, VCD, CSV, generated signals), option sets,
  scripted USB replies, and session files.
- **Expected outputs:** golden files: exported data, decoder annotations,
  the bytes sent to an instrument, and saved sessions.
- **Runners:** thin scripts that feed an input to one implementation and
  compare its output with the golden file. After a migration only the runner
  changes; the data and the comparison stay the same.

Golden files are produced once on the current stack, reviewed, and committed.
A comparison is exact unless a tolerance is written next to the file, with the
reason for it.

## Layers

| Layer | Boundary | Survives A | Survives B | Survives C |
|---|---|---|---|---|
| L1 CLI and file formats | `sigrok-cli` command line, every libsigrok input and output format, `-L`, `--show` | yes | yes | if the rewrite keeps a CLI or an equivalent converter |
| L2 Decoders | capture plus decoder stack in, annotations and Python, binary and meta output out | yes | yes | yes, when it loads the existing Python decoders |
| L3 Instrument wire | the USB transfers a configuration produces, and how replies are turned into samples | yes | yes | yes, by replaying the same USB transcripts |
| L4 Public C API | `libsigrok` and `libsigrokdecode` calls as a front end makes them | yes | yes | no |
| L5 PulseView behavior | open a file, stack a decoder, export, save and reload a session, the views it offers | yes | as scenario descriptions | as scenario descriptions |
| L6 Bench | the real DL16 and DSO-3062L | yes | yes | yes |

L1, L2, L3 and L6 cover option C too; L4 and L5 are the price of having a
GUI and an engine API at all, and become scenario descriptions when those
are replaced.

## What exists today

Counted over the active requirements on 2026-12-03, by linked tests:

| Application | Active requirements | With tests | Without | Without, needing an instrument |
|---|---|---|---|---|
| libsigrok | 251 | 99 | 152 | 84 (upstream drivers, no instrument here) |
| libsigrokdecode | 89 | 79 | 10 | 0 |
| PulseView | 154 | 55 | 99 | 0 |

How the existing tests map onto the layers:

- **libsigrokdecode decode tests** (`02_Tools/test/libsigrokdecode/`,
  122 tests): generated captures through the real engine, asserting
  annotations and outputs. Already L2. Their expectations live in Python
  assertions; turning them into golden files makes them runner-independent.
- **libsigrok `tests/main`** (124 Check tests): the public API. L4.
- **libsigrok `tests/internal`** (101 Check tests): the two first-party drivers
  and core internals on the fake USB bus (`tests/usb_fake.c`). The bus is the
  right boundary for L3; the tests reach it through `SR_PRIV` functions and
  need to go through the public API instead.
- **PulseView Boost.Test** (177 cases): internal classes (`pv::data::*`,
  `pv::Session`). They protect option A only.
- **Bench**: none automated (`01_Documentation/Testing.md`, "What is not in
  the suite").

## Work packages

Each package ends with its golden files committed and its runner in
`02_Tools/test/`, following the 77 contract in
[`01_Documentation/Testing.md`](../01_Documentation/Testing.md).

1. **L1 file formats.** A set of reference captures (logic, analog, mixed,
   with triggers and several samplerates), each converted through every
   output format with `sigrok-cli -O`, and each input format read back into
   `.sr`. The golden files are the outputs. Also `-L` and `--show` for the
   demo driver.
2. **L2 decoder baseline.** For every decoder: a capture, a stack and its
   options, and the annotation and output files `sigrok-cli -P ... -A` writes.
   Start from the inputs of the 122 existing tests, then cover the 10
   requirements that still have no test. Keep the current Python assertions as a second check.
3. **L3 USB transcripts.** Record, for each first-party driver scenario, the
   configuration, the OUT transfers it produces and the IN replies it is fed,
   as a text transcript. A replay runner drives the driver through the public
   API on the fake bus and compares the transfers. Move the existing
   `tests/internal` driver tests onto this. Upstream drivers have no
   transcripts unless an instrument is available.
4. **L4 public API.** Extend `tests/main` where requirements still lack tests:
   sessions, triggers, transforms, input and output module options.
5. **L5 PulseView scenarios.** Write each user-visible behavior as a scenario
   (steps and expected files), then drive it headless
   (`QT_QPA_PLATFORM=offscreen`) through the main window: open `.sr` and
   import formats, stack decoders, export annotations, save and reload `.pvs`
   sessions. The 99 PulseView requirements without tests are the checklist.
6. **L6 bench scripts.** `02_Tools/test/bench_atk_dl16.sh` first, since the
   DL16 is connected: sample rates, thresholds, PWM, triggers, a buffered and
   a continuous capture, and an unplug. It runs the requirements' `Manual:`
   steps and records the results. The DSO-3062L script follows when the
   instrument is attached. Both exit 77 without the instrument. They also
   confirm three fixes tested only on fake buses so far: SR-139 on the DL16,
   SR-130 on the DSO-3062L, and SR-059 (serial parity), which needs a 7o1 or
   7e1 serial meter.
7. **Freeze.** Tag the commit at which every golden file was generated as the
   baseline, and record the toolchain it ran on. Any later behavior change
   regenerates the affected golden files in the same commit, with the reason.

Packages 1, 2 and 5 touch separate trees and can run in parallel; 3 and 4
share `05_Software/libsigrok/tests/` and run one after the other; 6 needs a
build of this branch that reaches USB.

## After the migration

1. Build the migrated stack.
2. Point each runner at it (paths, binary names, the new CLI if it changed).
3. Run the suite; every difference is either a defect of the migration or
   an intended change, which then gets a new golden file and a line in
   `CHANGELOG.md`.
4. Run the bench scripts on both instruments.

## Decisions needed

- **Which layers are worth their cost before the target is chosen.** L1, L2
  and L6 pay off for every option; L5 is the most work and helps option A
  most.
- **Tolerances.** Analog output and floating-point text formats may differ in
  the last digit between toolchains; decide whether to compare those exactly
  or with a stated tolerance.
- **Upstream drivers.** The 84 instrument-only requirements stay manual unless
  someone records transcripts with the instruments.

## Decided

- **Defect fixes before the freeze** (2026-12-03): fix first, then freeze. The
  most serious known defects of each project were fixed before any golden file
  is generated. What remains is listed in
  [`06_SoftwareDocu/known-defects/`](../06_SoftwareDocu/known-defects/README.md)
  and is part of the behavior the baseline records; a later fix marks its row
  and regenerates the golden files it changes in the same commit.
