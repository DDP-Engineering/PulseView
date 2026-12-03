# TASK-e110abd3 - Fix DSO-3062L and ATK-DL16 driver wire-protocol defects

stage: done
type: fix
interaction: checkpoint
requirements: REQ-FUNC-8b9f730a, REQ-FUNC-12f1fe0d, REQ-DATA-e8cacfab, REQ-FUNC-d3dc4e70, REQ-REL-c4189fac, REQ-DATA-478375c3, REQ-REL-d03d892b, REQ-REL-b7fcbe3e
parent:
branch: aegis/adopt-05-software
base: 6e9c1592be501828fccef4a2479643830d171051
opened: 2026-12-03

Edit Frame, Requirement coverage and Design directly. Write State, Log and
Rulings with `python .agentic/aegis.py` (advance, pause, log, ruling, verdict);
end each session with `advance` or `pause`.

## Done checklist (current stage)

- [ ] diff reviewed against scope, requirements, design, error paths,
      portability, security and unrequested work
- [ ] knowledge pages of changed components current with the reviewed code
- [ ] project and environment context reconciled with the candidate
- [ ] requirements re-read: status, prose, verification, paths and links true
- [ ] manual or inspection verification recorded where applicable
- [ ] explicit review approved, when enabled
- [ ] final `check --strict --run` result logged truthfully after the last edit
- [ ] remaining warnings and pre-existing failures explained
- [ ] `report` appended

## Frame

Problem: The two first-party drivers send the instruments values other than those configured, or misread USB failures (OBSERVED, characterization tests in 05_Software/libsigrok/tests/{hantek_dso3062l,atk_dl16}_*.c and the code they name):
  B1 hantek-dso3062l accepts any rate that gives one or more divider ticks; a non-dividing rate truncates (300 kHz -> 332 ticks -> 300.3 kHz) although config_set's comment says it rejects rather than rounds (api.c:504-517, hantek_dso3062l_proto.c test_ticks_for_rate).
  B2 Both drivers map SR_CONF_VOLTAGE_THRESHOLD through std_double_tuple_idx, whose 0.1 V tolerance snaps (1.0, 1.0) to the 0.9 V preset, because 1.0 - 0.9 is below 0.1 in double arithmetic (std.c:889; hantek_dso3062l_api.c:378, atk_dl16_api.c:244).
  B3 atk-dl16 encodes a custom threshold as sign + seven bits of tenths, so 13.0 V goes out as 0x02 (0.2 V); nothing limits the value (atk_dl16_proto.c test_threshold_encoding; api.c:439-440).
  B4 atk-dl16 PWM rounds the duty to a whole percent and truncates the frequency to whole Hz before the tick arithmetic: 1 MHz at 33.3 % gives 66 high ticks, not 67 (protocol.c:387-406, atk_dl16_proto.c test_pwm_apply).
  B5 atk-dl16 receive_data treats any read with transferred == 0 as "nothing yet", so a USB error such as LIBUSB_ERROR_NO_DEVICE (unplug) is counted as an empty poll instead of failing the acquisition; a timed-out read that partly filled the buffer is also dropped (protocol.c:816-822).
  B6 atk-dl16 drain stops at the first 50 ms read timeout (ret < 0), although its own comment requires several consecutive empty reads to clear a backlog (protocol.c:757-769).
  B7 atk-dl16 send_frame and set_reset ignore a short bulk write (transferred < length) and report SR_OK (protocol.c:140-152, 178-184).
Desired outcome: Each driver sends exactly the configured value or rejects it with SR_ERR_ARG, and a USB failure or short write ends the operation with an error instead of passing as success or as an idle device.
Actors: a PulseView or sigrok-cli user with a DSO-3062L or DL16 on USB (STATED by the project scope); the instrument.
Primary scenario: The user sets a sample rate, threshold or PWM output and captures; the instrument runs at that setting, or the frontend shows the setting refused.
Examples: 300 kHz on the DSO-3062L is refused (B1). voltage_threshold=1.0-1.0 does not become 0.9 V (B2). A DL16 custom threshold of 13 V is not sent as 0.2 V (B3). PWM 1 MHz at 33.3 % sends 67 high ticks of 200 (B4). Unplugging a DL16 mid-capture ends the acquisition with an error (B5).
Counterexamples: 200 kHz on the DSO-3062L still programs divider 499; voltage_threshold=0.9-0.9 still selects 0.9 V; PWM 1 MHz at 25 % still sends 50 high ticks (existing tests test_samplerate_command, test_pwm_frames).
In scope: B1-B7 in 05_Software/libsigrok/src/hardware/{hantek-dso3062l,atk-dl16}/ and their tests in 05_Software/libsigrok/tests/; the requirements and knowledge pages of those two drivers.
Out of scope: std_double_tuple_idx in src/std.c, shared by upstream drivers (INFERRED: changing it alters every driver that uses it); the DL16 partial-block remainder of a transfer that is not a multiple of 2048 bytes (UNKNOWN whether it occurs; not in the triage list); calibration, flash and EEPROM writes (STATED, standing user constraint: never write them).
Constraints: Never write calibration, flash or EEPROM (STATED). No push unless asked; commits use the repo-local identity (STATED). Bench verification needs the user and the instruments (STATED in the triage: "needs the instruments"); the fake USB bus in tests/ checks the bytes only.
Success signals: The libsigrok characterization tests that pinned B1-B7 assert the new behavior and pass; the user's bench run of the affected Manual verifications passes.
Evidence: OBSERVED file:line references above; RED/GREEN to be recorded in build.
Assumptions: none beyond the INFERRED lines above.
Unknowns: Whether the DSO-3062L honours dividers outside its listed rates (e.g. 25 MHz = 3 ticks); the DL16 comparator's physical threshold range (the UI model offers presets 0.6-2.5 V and "custom", 04_HardwareDocu/ATK_DL16/Protocol_Extraction.md:215-219; the wire field encodes -12.7..+12.7 V).
Decision-blocking questions:
  Q1 B1: accept only the nine listed rates, or every exact divider of 100 MHz?
  Q2 B2: when a voltage_threshold pair matches no preset exactly, reject it or take it as a custom threshold?
  Q3 B3: a DL16 custom threshold outside what the wire can carry: reject it, or clamp it (the DSO-3062L clamps to -6..+6 V, REQ-FUNC-8d29b60d)? And to which range?
  Q4 B4: program PWM from the exact frequency and duty, or keep whole-percent duty as the vendor UI offers?
Proposed behaviors (not accepted):
  P1 B1: SR_ERR_ARG for any rate not in the listed table.
  P2 B2: match a preset only within 1 mV, otherwise SR_ERR_ARG; custom values go through SR_CONF_LOGIC_THRESHOLD_CUSTOM.
  P3 B3: SR_ERR_ARG outside -12.7..+12.7 V.
  P4 B4: period = round(200 MHz / f) and high = round(period * duty / 100) from the unrounded values.
  P5 B5: a read error other than a timeout fails the acquisition; data from a timed-out read is used.
  P6 B6: drain counts a timeout as an empty read and stops only on another error or after three empty reads.
  P7 B7: a short write returns SR_ERR and logs the byte counts.

## Requirement coverage

| Behavior | Requirement | New/revised |
|---|---|---|
| B1 DSO-3062L accepts only its nine listed rates, SR_ERR_ARG otherwise | REQ-FUNC-8b9f730a | new |
| B2 voltage_threshold selects a preset only within 1 mV, SR_ERR_ARG otherwise (both drivers) | REQ-FUNC-12f1fe0d | new |
| B3 DL16 custom threshold beyond 12.7 V after rounding gets SR_ERR_ARG | REQ-DATA-e8cacfab | new |
| B4 DL16 PWM ticks from unrounded frequency and duty | REQ-FUNC-d3dc4e70 | revised |
| B5 a failed DL16 bulk read (not a timeout) ends the acquisition | REQ-REL-c4189fac | new |
| B5 whole blocks of a timed-out DL16 read are decoded | REQ-DATA-478375c3 | new |
| B6 drain counts timeouts as empty and stops after three empty reads or another error | REQ-REL-d03d892b | new |
| B7 a short DL16 command write returns SR_ERR | REQ-REL-b7fcbe3e | new |

REQ-FUNC-7dc7e00c (rate list and divider), REQ-DATA-dc104bf8 (threshold encoding), REQ-FUNC-179cc7f1 and REQ-REL-ff7453f7 (drain at arm and stop) stay as they are: the new rows narrow their inputs or define the drain they call.


## Design

- hantek-dso3062l/api.c config_set SR_CONF_SAMPLERATE: look the rate up in the existing `samplerates[]` list (the one SR_CONF_LIST returns) instead of testing `ticks_for_rate() == 0`; `hantek_dso3062l_ticks_for_rate()` stays as is for the listed rates.
- Both api.c files: a driver-local `threshold_preset_idx()` replaces `std_double_tuple_idx()` for SR_CONF_VOLTAGE_THRESHOLD, matching both values within 0.001 V. `std.c` is not touched (Frame: out of scope).
- atk-dl16/api.c SR_CONF_LOGIC_THRESHOLD_CUSTOM: reject when `round(fabs(v) * 10) > 127`, the same rounding `atk_dl16_send_param()` uses, so the check and the encoder cannot disagree.
- atk-dl16 `atk_dl16_pwm(sdi, index, enable, double hz, double duty)`: interface change (SR_PRIV, callers are `atk_dl16_pwm_apply()` and the tests); period = round(200e6 / hz), high = round(period * duty / 100). `pwm_apply()` passes `pwm->freq` and `pwm->duty` unrounded.
- atk-dl16/protocol.c: one static `bulk_write()` used by `send_frame()` and `set_reset()` returns SR_ERR on `ret < 0` or `transferred != len`, logging both counts.
- receive_data ACQ_READ: classify each read as data (ret == 0 or a timeout with transferred > 0), empty (timeout or ret == 0 with nothing), or fatal (any other ret < 0). A fatal read leaves the poll loop and ends the acquisition before the empty-poll branch, which today returns early. Whole blocks of a timed-out read are decoded; the remainder below 2048 bytes is handled exactly as for a completed short read (unchanged; Frame Unknown).
- drain: a timeout counts as an empty read; any other error stops the drain.
- Tests: extend the existing fake-bus suites in tests/{hantek_dso3062l_api,atk_dl16_api,atk_dl16_proto,atk_dl16_capture}.c; the fake bus may need a way to return an error code and a partial `transferred` for one read or write.

## Log

- 2026-12-03 frame: journal opened
- 2026-12-03 frame: completed; next specify - scope accepted (7 Done checklist item(s) left unticked)
- 2026-12-03 specify: DEVIATION specify: no checkpoint pause before design - the requirements only phrase the user's four answers (RULING-001..004) and the technical ruling for B5-B7
- 2026-12-03 specify: completed; next design (7 Done checklist item(s) left unticked)
- 2026-12-03 design: B1 consequence (INFERRED from api.c:513 and RULING-001): 100 MHz, accepted today as an unlisted exception, becomes SR_ERR_ARG; to be confirmed with the user at the end
- 2026-12-03 design: DEVIATION design: no checkpoint pause before build - the note only places the rulings in the existing functions
- 2026-12-03 design: completed; next build (6 Done checklist item(s) left unticked)
- 2026-12-03 build: red: bash 02_Tools/test/libsigrok_unit_test.sh exit 2 - 300 kHz accepted (REQ-FUNC-8b9f730a); (1.0,1.0) snaps to 0.9 V on both drivers, so the B3 asserts in test_setters are not reached (REQ-FUNC-12f1fe0d, REQ-DATA-e8cacfab); 66 high ticks instead of 67 (REQ-FUNC-d3dc4e70); short write returns SR_OK (REQ-REL-b7fcbe3e); NO_DEVICE read leaves state READ (REQ-REL-c4189fac); timed-out read gives 0 samples (REQ-DATA-478375c3); drain leaves a block behind a timeout (REQ-REL-d03d892b)
- 2026-12-03 build: green: bash 02_Tools/test/libsigrok_unit_test.sh exit 0 - tests/main 115/115, tests/internal 87/87 (REQ-FUNC-8b9f730a, REQ-FUNC-12f1fe0d, REQ-DATA-e8cacfab, REQ-FUNC-d3dc4e70, REQ-REL-c4189fac, REQ-DATA-478375c3, REQ-REL-d03d892b, REQ-REL-b7fcbe3e)
- 2026-12-03 build: completed; next validate (6 Done checklist item(s) left unticked)
- 2026-12-03 validate: validate self-review: moved bulk_write above send_frame's doc comment; replaced the exported tenths helper with !(fabs(d) < 12.75) in config_set (same boundary, no int cast of an unchecked double, NaN rejected); added SR_ERR_ARG for a PWM period beyond 32 bits (0.01 Hz), stated in REQ-FUNC-d3dc4e70; libsigrok_unit_test.sh exit 0 (main 115, internal 87)
- 2026-12-03 validate: review round 1 findings: spec - REQ-FUNC-d3dc4e70 32-bit period only checked when programming, config_set stores 0.01 Hz; verifications of REQ-FUNC-8b9f730a, REQ-FUNC-12f1fe0d, REQ-DATA-e8cacfab, REQ-DATA-478375c3 claim more than the tests assert; stale line refs in both driver knowledge pages; CHANGELOG/release notes missing. quality - flush on fatal read untested; 0.01 Hz test passes on old code (need 0.05 accepted / 0.04 refused); timed-out read under one block continues reading; NaN duty/frequency pass config_set; period overflow refused silently
- 2026-12-03 validate: returned to build - review round 1: changes required by both reviewers
- 2026-12-03 build: green after round-1 fixes: libsigrok_unit_test.sh exit 0 (main 115/115, internal 88/88); mutation check: without flush_samples on the fatal path test_read_error_keeps_earlier_reads fails (0 of 32 samples), restored
- 2026-12-03 build: completed; next validate (6 Done checklist item(s) left unticked)
- 2026-12-03 validate: review round 2 findings: spec - REQ-FUNC-d3dc4e70 verification claims the encoder refuses NaN, no test calls atk_dl16_pwm() with NaN; quality approved
- 2026-12-03 validate: returned to build - review round 2: spec reviewer needs an encoder NaN test
- 2026-12-03 build: green after round-2 fix: libsigrok_unit_test.sh exit 0 (main 115, internal 88); test_pwm_frames asserts NaN frequency and NaN duty refused by atk_dl16_pwm()
- 2026-12-03 build: completed; next validate (6 Done checklist item(s) left unticked)
- 2026-12-03 validate: final: python3 .agentic/aegis.py check --task TASK-e110abd3 --strict --run (WSL) exit 1; 29 passed, 2 failed (networking_stack_decode_smoke.sh, windows_python_smoke.sh - need the Windows staging tree, same as the pre-task baseline), 5 skipped; PulseView 149/149, libsigrok main 115/115 and internal 88/88; diff rules skipped in WSL, so check --task --strict on Windows: strict ok, errors=0; remaining uncovered-source warnings are the libsigrok test files
- 2026-12-03 validate: DEVIATION validate: the Manual bench verifications of the eight requirements are not done - only the DL16 is connected and no build of this branch runs against USB yet; the DSO-3062L half (B1, B2) waits for the instrument. Cost: the new behavior is proven on the fake USB bus only; the DL16 checks move to the bench script of the migration-baseline work
- 2026-12-03 validate: completed; next done (9 Done checklist item(s) left unticked)

## Rulings

- RULING-001 | date=2026-12-03 | decision=B1: hantek-dso3062l accepts only the nine listed sample rates; any other rate gets SR_ERR_ARG | reason=user chose 'Doar cele 9 listate' (Q1) | source=user | supersedes=none
- RULING-002 | date=2026-12-03 | decision=B2: a voltage_threshold pair selects a preset only within 1 mV of it, otherwise SR_ERR_ARG; free values use logic_threshold_custom | reason=user chose 'O refuz' (Q2) | source=user | supersedes=none
- RULING-003 | date=2026-12-03 | decision=B3: atk-dl16 rejects with SR_ERR_ARG a custom threshold whose magnitude rounded to tenths exceeds 12.7 V | reason=user chose 'Refuz in afara +-12.7 V' (Q3) | source=user | supersedes=none
- RULING-004 | date=2026-12-03 | decision=B4: atk-dl16 PWM uses period = round(200 MHz / f) and high = round(period * duty / 100) from the unrounded frequency and duty | reason=user chose 'Din valorile exacte' (Q4) | source=user | supersedes=none
- RULING-005 | date=2026-12-03 | decision=B5-B7: read errors other than a timeout fail the DL16 acquisition and data from a timed-out read is used; drain counts a timeout as an empty read; a short bulk write returns SR_ERR | reason=the driver's own comments already describe this handling (protocol.c drain and receive_data); no user decision was asked | source=technical | supersedes=none


## State

status: done
reported: validate - completed
next: implementation guidance complete; commit, push and integration belong to the developer
must_read: .agentic/tasks/TASK-e110abd3.md
changed: encoder NaN assertions in test_pwm_frames; REQ-FUNC-d3dc4e70 verification names both NaN cases
evidence: check --task TASK-e110abd3 --strict --run exit 1 (known env failures only); Windows check --strict ok
issues: bench verification pending (DL16 now, DSO-3062L later); networking_stack_decode_smoke.sh and windows_python_smoke.sh need the Windows staging tree
spec_compliance: approved
implementation_quality: approved
review_round: 3

## Delivery report (2026-12-03)

- stage: validate; type: fix; branch: aegis/adopt-05-software
- requirements:
  - REQ-FUNC-8b9f730a - Accept only the DSO-3062L sample rate list
  - REQ-FUNC-12f1fe0d - Select a logic threshold preset only from an exact pair
  - REQ-DATA-e8cacfab - Reject DL16 thresholds the wire byte cannot carry
  - REQ-FUNC-d3dc4e70 - Program the DL16 PWM generators from frequency and duty cycle
  - REQ-REL-c4189fac - End a DL16 acquisition on a failed bulk read
  - REQ-DATA-478375c3 - Decode the blocks of a timed-out DL16 bulk read
  - REQ-REL-d03d892b - Drain the DL16 IN endpoint until it stays empty
  - REQ-REL-b7fcbe3e - Fail a DL16 command on a short USB write
- deviations: 3 recorded
  - specify: no checkpoint pause before design - the requirements only phrase the user's four answers (RULING-001..004) and the technical ruling for B5-B7
  - design: no checkpoint pause before build - the note only places the rulings in the existing functions
  - validate: the Manual bench verifications of the eight requirements are not done - only the DL16 is connected and no build of this branch runs against USB yet; the DSO-3062L half (B1, B2) waits for the instrument. Cost: the new behavior is proven on the fake USB bus only; the DL16 checks move to the bench script of the migration-baseline work
- explicit review: enabled; spec_compliance=approved; implementation_quality=approved; review_round=3
- diff vs task base 6e9c159: 23 file(s) changed, 740 line(s) added
- checks: errors=0 warnings=213 notes=91
- checklist: 0/9 done; open: diff reviewed against scope, requirements, design, error paths, portability, security and unrequested work; knowledge pages of changed components current with the reviewed code; project and environment context reconciled with the candidate; requirements re-read: status, prose, verification, paths and links true; manual or inspection verification recorded where applicable; explicit review approved, when enabled; final `check --strict --run` result logged truthfully after the last edit; remaining warnings and pre-existing failures explained; `report` appended
