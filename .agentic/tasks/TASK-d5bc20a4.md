# TASK-d5bc20a4 - PulseView: save every segment, per-segment trigger time, analog range without 0, SI prefixes in time entry

stage: done
type: fix
interaction: checkpoint
requirements: REQ-FUNC-13fa04b7, REQ-FUNC-4a3dc3c7, REQ-FUNC-3cdd4cc6, REQ-UX-c43ac622
parent:
branch: aegis/adopt-05-software
base: 8e5a149e09f4907f13957ef3b8d236256c730b02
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

Problem: Four PulseView defects found in the pre-freeze triage (.work/defects/pulseview.md) are stated as the intended behavior by active requirements, so they could not be fixed without changing those requirements (OBSERVED; fail-first tests in the side session reproduced all four):
  PV-007 StoreSession saves only the first segment of every channel; three demo frames saved as `binary` give 1000 bytes, not 3000 (pv/storesession.cpp:100-170; REQ-FUNC-13fa04b7 "write the first segment").
  PV-011 A trigger's time is the largest sample count summed over all segments, so a trigger in segment 1 or later is placed after the end of its own segment; segment 2 with 250 samples gives 2250 (pv/session.cpp:1453-1490; REQ-FUNC-4a3dc3c7 "largest number of samples received so far").
  PV-019 AnalogSegment's minimum and maximum start at 0, so the range of an all-positive or all-negative signal always includes 0 and the "Signal average" A2L threshold of a 1..3.3 V signal is 1.65 V instead of 2.15 V (pv/data/analogsegment.cpp:54-55; REQ-FUNC-3cdd4cc6 "both starting at 0"; test range_starts_at_zero_for_positive_signals).
  PV-089 The timestamp spin box takes only the leading decimal number, so "1 ms" and "1e-3" are both read as 1 s, and text after the number is ignored (pv/widgets/timestampspinbox.cpp:98-127; REQ-UX-c43ac622).
Desired outcome: A save writes every segment; a trigger lies at its sample within its own segment; the analog value range is the range of the samples; a typed time with an SI prefix or an exponent means that value, and anything else keeps the previous value.
Actors: a PulseView user capturing multi-frame data, using A2L conversion, or typing a marker time (INFERRED from the affected views).
Primary scenario: The user captures 3 frames, saves them and gets all three; types "1 ms" into a flag's time and the flag moves to 1 ms.
Examples: 3 frames x 1000 samples saved as `binary` -> 3000 bytes. Trigger in segment 2 after 250 samples -> 250 / samplerate. 32 samples of 2.5 V -> range (2.5, 2.5). "1 ms" -> 0.001 s, "2.5E2 ms" -> 0.25 s, "20 n" -> 20 ns.
Counterexamples: A one-frame capture saves as before; a trigger in segment 0 is unchanged; a signal crossing 0 keeps its range; "-0.25" is still -250 ms; the trace view's autorange still includes 0 (pv/views/trace/analogsignal.cpp:667 starts its own min and max at 0 to split the divs around zero).
In scope: PV-007, PV-011, PV-019, PV-089 in 05_Software/pulseview/pv/{storesession,session}.{cpp,hpp}, pv/data/analogsegment.{cpp,hpp}, pv/widgets/timestampspinbox.cpp, their tests, and the four requirements.
Out of scope: marking segment boundaries in a saved file (OBSERVED: srzip has no segment concept and libsigrokcxx cannot create frame packets, side-session notes); a cursor range in a segment other than the first (the old code also used the first, not a regression); the trace view's zero-based autorange (INFERRED intended: it lays the divs out around 0).
Constraints: No push; repo-local identity; no license headers (STATED, standing). The baseline freeze follows these fixes (STATED: "Fix first, then freeze").
Success signals: The fail-first tests in test/storesession.cpp, test/session.cpp, test/view/timestampspinbox.cpp and test/data/analogsegment_envelope.cpp fail on 8e5a149 and pass after; the full PulseView suite passes.
Evidence: OBSERVED file:line above; patch and tests from the PulseView pre-freeze session (side-session notes, pulseview-blocked-rows/).
Assumptions: none beyond the INFERRED lines.
Unknowns: none blocking.
Decision-blocking questions: Q1 change the four requirements so the fixes can land? Answered by the user: "Yes, rule on them".
Proposed behaviors: accepted with Q1:
  P1 PV-007 save every segment in turn, concatenated, up to the smallest segment count of the enabled channels; a sample range applies to the first segment only.
  P2 PV-011 trigger time = the highest sample count any signal data holds for the trigger's segment, divided by the rate.
  P3 PV-019 the range starts empty and grows from the first sample; an empty segment reports (0, 0).
  P4 PV-089 accept sign, decimal mantissa, optional exponent, optional SI prefix (y..Y, u or micro sign) and optional "s"; the whole text must match, otherwise restore the previous value.

## Requirement coverage

| Behavior | Requirement | New/revised |
|---|---|---|
| P1 PV-007 a save writes every segment in turn; a sample range applies to the first segment | REQ-FUNC-13fa04b7 | revised |
| P2 PV-011 a trigger lies at the sample count of its own segment | REQ-FUNC-4a3dc3c7 | revised |
| P3 PV-019 an analog segment's range is that of its samples, (0, 0) while empty | REQ-FUNC-3cdd4cc6 | revised |
| P4 PV-089 the spin box reads sign, number, exponent, SI prefix and "s"; anything else keeps the old value | REQ-UX-c43ac622 | revised |

The error responses of REQ-FUNC-13fa04b7 (no data, no channel, range beyond the data) are unchanged and stay in that requirement, as before. REQ-FUNC-23430f6d (Signal average = midpoint of min and max) is unchanged; it now sees the real range.

## Design

- PV-007 StoreSession::start builds one `Part` per segment index (the logic segment, one analog segment per enabled analog channel, start sample, count), stopping at the smallest segment count; a sample range keeps only part 0. store_proc walks the parts in order through the same block loop, so the output module sees one continuous stream. `start_sample_` goes; `sample_count_` becomes the total over all parts and still drives progress.
- PV-011 The sample count moves into a static `Session::trigger_sample_in_segment(all_data, segment_id)`, which takes the maximum `get_sample_count()` over segments whose `segment_id()` matches. Being static and pure, it is tested without a device; feed_in_trigger only calls it.
- PV-019 AnalogSegment starts min at FLT_MAX and max at the lowest float, so the first sample sets both; get_min_max returns (0, 0) while min > max (no sample counted). Notify on change is unchanged. Consumers: SignalBase's A2L presets read the true range (intended); AnalogSignal::perform_autoranging still starts at 0 itself (RULING-003).
- PV-089 One anchored QRegularExpression over the whole text (sign, mantissa, exponent, prefix, "s"); the prefix becomes a power of ten added to the exponent, and the value is built as a decimal string "<sign><mantissa>e<exp>" for Timestamp, so it stays exact. QRegularExpression is used on Qt 5 too (available since Qt 5.0), which drops the QRegExp branch.
- Alternatives not taken: marking segment boundaries in the file (no frame packet in libsigrokcxx); a has_range_ flag in AnalogSegment (the sentinel pair needs no extra state).

## Log

- 2026-12-03 frame: journal opened
- 2026-12-03 frame: completed; next specify - scope accepted: user answered 'Yes, rule on them' (7 Done checklist item(s) left unticked)
- 2026-12-03 specify: completed; next design (7 Done checklist item(s) left unticked)
- 2026-12-03 design: completed; next build - design recorded; no open design question (6 Done checklist item(s) left unticked)
- 2026-12-03 build: red: wsl bash 02_Tools/test/pulseview_unit_test.sh exit 201, 166/174 - every_logic_segment_is_saved 1000 != 3000, every_analog_segment_is_saved 1000 != 3000 (REQ-FUNC-13fa04b7)
- 2026-12-03 build: red: same run - trigger_position_counts_only_its_own_segment 2250 != 1000/250/0 with the old summing logic in the new helper (REQ-FUNC-4a3dc3c7)
- 2026-12-03 build: red: same run - range_is_that_of_the_samples (0, 2.5) for 2.5 V, incomplete_trailing_block_is_left_out_of_range (0, 1) (REQ-FUNC-3cdd4cc6); si_prefix_scales_the_value, exponent_is_honoured, malformed_text_keeps_the_old_value read '1 ms' and '1e-3' as 1 s (REQ-UX-c43ac622)
- 2026-12-03 build: DEVIATION build: the PV-007/011/089 code came ready-made from the pre-freeze side session and was applied before the red run; the red run used HEAD sources (session.cpp with the old summing logic in the new helper) and the anchor was taken after it - the red evidence is unchanged, the anchor already holds session.cpp/hpp as modified
- 2026-12-03 build: green: wsl bash 02_Tools/test/pulseview_unit_test.sh exit 0, 174/174 (REQ-FUNC-13fa04b7, REQ-FUNC-4a3dc3c7, REQ-FUNC-3cdd4cc6, REQ-UX-c43ac622)
- 2026-12-03 build: completed; next validate (6 Done checklist item(s) left unticked)
- 2026-12-03 validate: review round 1: spec - S1 ui-widgets page line 20 still says no test; S2 13fa04b7 verification claims a one-frame test that does not exist; S3 range path untested and Manual steps unlabelled; S4 empty range not stated; S5 exponent overflow; S6 release-notes Fixed over its entry limit. quality - Q1 micro sign U+00B5 refused; Q2 exponent unbounded (toInt overflow, UB, huge display); Q3 range branch untested; Q4 helper duplicates segment_sample_count_; Q5 FLT_MAX/lowest sentinels mishandle all-inf samples
- 2026-12-03 validate: returned to build - review round 1 findings S1-S6, Q1-Q5
- 2026-12-03 build: green: wsl bash 02_Tools/test/pulseview_unit_test.sh exit 0, 177/177 after round-1 fixes (Q1 micro sign, Q2/S5 exponent within +-30 in 64 bits, Q3/S3 range tests, Q5 infinity sentinels, S1/S2/S4/S6 docs)
- 2026-12-03 build: mutation: undoing Q1, Q2, Q5 and the range limit fails 4/177 - si_prefix_scales_the_value, out_of_range_exponent_keeps_the_old_value (Timestamp throws runtime_error on 1e2147483650), range_is_that_of_the_samples (FLT_MAX, inf), sample_range_is_taken_from_the_first_segment 2400 != 800; sources restored
- 2026-12-03 build: completed; next validate (6 Done checklist item(s) left unticked)
- 2026-12-03 validate: final: python .agentic/aegis.py check --task TASK-d5bc20a4 --strict --run exit 1; 24 passed, 2 failed (networking_stack_decode_smoke.sh, windows_python_smoke.sh - the known Windows-staging failures, pre-existing), 10 skipped (container suites unreachable from Git Bash); plus wsl bash 02_Tools/test/pulseview_unit_test.sh exit 0, 177/177 on the final tree; 200 warnings are register-wide no-linked-tests/manual notes, none on this task's requirements
- 2026-12-03 validate: DEVIATION validate: the strict proof skips the container suites under Git Bash, so PulseView was proved by a separate WSL run of its suite on the same final tree - libsigrok and libsigrokdecode are untouched by this task and were not rerun
- 2026-12-03 validate: manual: not performed - REQ-FUNC-4a3dc3c7 (demo frames with trigger in the GUI) and REQ-UX-c43ac622 (flag popup, arrows); the automated tests cover the rules, the GUI walk-through remains for the user
- 2026-12-03 validate: completed; next done (9 Done checklist item(s) left unticked)
- 2026-12-03 done: Manual GUI checks passed on an AppImage built from 89858b4 plus the reworded REQ-FUNC-4a3dc3c7 step, run under WSLg with the demo device (user ran the GUI). REQ-UX-c43ac622: a flag popup took '-0.25', '1 ms', '1e-3', '5 us', kept the value on 'abc', and stepped 1 us per arrow. REQ-FUNC-4a3dc3c7: 1 MHz, 10 k samples, 20 % pre-trigger, D0 rising; the marker sat at the capture start, and sigrok-cli from the same AppImage put the trigger at sample 4, D0's first rising edge (4 pre-trigger samples, <= 2000). Only segment 0 can be triggered by hand; the Manual step was reworded to say so.
- 2026-12-03 done: DEVIATION validate: the trigger-marker check is weak - the demo D0 pattern rises at sample 4, so the pre-trigger ratio is never reached and the check cannot tell the fix from the old code; later segments rely on SessionTest/trigger_position_counts_only_its_own_segment - accepted, no instrument here triggers per frame.

## Rulings

- RULING-001 | date=2026-12-03 | decision=Revise REQ-FUNC-13fa04b7, REQ-FUNC-4a3dc3c7, REQ-FUNC-3cdd4cc6 and REQ-UX-c43ac622 so PV-007, PV-011, PV-019 and PV-089 are fixed | reason=User answered 'Yes, rule on them'; the requirements recorded defects as intended behavior and the baseline freeze follows the fixes | source=user | supersedes=none
- RULING-002 | date=2026-12-03 | decision=PV-007: segments are saved concatenated; a sample range applies to the first segment only | reason=srzip has no segment concept and libsigrokcxx cannot create frame packets; the old range code also used the first segment | source=technical | supersedes=none
- RULING-003 | date=2026-12-03 | decision=PV-019: only the segment range changes; the trace view autorange keeps starting at 0 | reason=AnalogSignal::perform_autoranging lays the divs out around 0 by design; the defect is the A2L Signal-average threshold | source=technical | supersedes=none
- RULING-004 | date=2026-12-03 | decision=Q4 declined: feed_in_trigger keeps the static Session::trigger_sample_in_segment rather than get_segment_sample_count | reason=The demo driver fires its soft trigger once (trigger_fired is never reset per frame), so the helper is the only device-free way to test a trigger in segment 1 or later; it reads the live segments, so it holds no second stored count that could drift | source=technical | supersedes=none


## State

status: done
reported: validate - completed
next: implementation guidance complete; commit, push and integration belong to the developer
must_read: .agentic/tasks/TASK-d5bc20a4.md
changed: round-1 fixes
evidence: check --strict --run exit 1 (2 known pre-existing Windows-staging failures); pulseview_unit_test.sh via WSL exit 0, 177/177
issues:
spec_compliance: approved
implementation_quality: approved
review_round: 2

## Delivery report (2026-12-03)

- stage: validate; type: fix; branch: aegis/adopt-05-software
- requirements:
  - REQ-FUNC-13fa04b7 - Save sample data through a libsigrok output format
  - REQ-FUNC-4a3dc3c7 - Record trigger positions per segment
  - REQ-FUNC-3cdd4cc6 - Build analog min/max envelopes and track the value range
  - REQ-UX-c43ac622 - Edit marker times in a timestamp spin box
- deviations: 2 recorded
  - build: the PV-007/011/089 code came ready-made from the pre-freeze side session and was applied before the red run; the red run used HEAD sources (session.cpp with the old summing logic in the new helper) and the anchor was taken after it - the red evidence is unchanged, the anchor already holds session.cpp/hpp as modified
  - validate: the strict proof skips the container suites under Git Bash, so PulseView was proved by a separate WSL run of its suite on the same final tree - libsigrok and libsigrokdecode are untouched by this task and were not rerun
- explicit review: enabled; spec_compliance=approved; implementation_quality=approved; review_round=2
- diff vs task base 8e5a149: 24 file(s) changed, 751 line(s) added
- checks: errors=0 warnings=200 notes=91
- checklist: 0/9 done; open: diff reviewed against scope, requirements, design, error paths, portability, security and unrequested work; knowledge pages of changed components current with the reviewed code; project and environment context reconciled with the candidate; requirements re-read: status, prose, verification, paths and links true; manual or inspection verification recorded where applicable; explicit review approved, when enabled; final `check --strict --run` result logged truthfully after the last edit; remaining warnings and pre-existing failures explained; `report` appended
