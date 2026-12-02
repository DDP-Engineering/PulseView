# TASK-6ec546a4 - Adopt the migration-affected repositories in 05_Software

stage: done
type: adopt
interaction: checkpoint
requirements:
parent:
branch: aegis/adopt-05-software
base: 970cdd89dad050276db99928a7583752891aabab
opened: 2026-12-02

Edit Frame, Requirement coverage and Design directly. Write State, Log and
Rulings with `python .agentic/aegis.py` (advance, pause, log, ruling, verdict);
end each session with `advance` or `pause`.

## Done checklist (current stage)

- [x] component breakdown proposed and reviewed by the owner
- [x] every agreed component has a knowledge page
- [x] every knowledge page routes a request to owned source and focused tests,
      with boundaries and invariants derived from current evidence
- [x] agreed component behaviors are covered by requirements; disputed
      behavior is recorded with evidence for owner clarification
- [x] `linked_tests` point at the existing tests that verify them
- [x] untested behaviors visible through requirement links and `check`, not
      duplicated line by line in the Log
- [ ] suspected defects logged as future tasks, with requirement prose
      reserved for agreed behavior
- [x] `check` reports no errors over the whole tree
- [ ] report appended and the owner agreed to close

## Frame

Problem: The stack is about to be migrated (Qt 5 -> Qt 6, glibmm-2.4 ->
glibmm-2.68, newer embedded Python; see
`00_Planning/Stack_Modernization_Assessment.md`). The repositories that
migration touches have no AEGIS knowledge pages or requirements, so the
migration would start without a map or a regression baseline. (OBSERVED:
`aegis.py components` lists only `linux-build-tooling`.)
Desired outcome: Each migration-affected repository under `05_Software/` is
adopted in full: knowledge pages for every component, requirements for its
behavior, existing tests linked, untested behavior visible through `check`.
Actors: Owner (approves component lists and closes); orchestrating session
(this journal); one adoption session per repository (child journals).
Primary scenario: Survey each repository in its own child journal, agree the
component lists with the owner, adopt component by component, close.
Examples: `pulseview` -> components such as trace view, data model, session.
Counterexamples: Adopting only the `bindings/cxx` slice of `libsigrok`;
adopting `sigrok-cli`, `libserialport`, `libusb`, `sigrok-util` or
`protocol_probe`.
In scope: Whole repositories `05_Software/pulseview`,
`05_Software/libsigrok`, `05_Software/libsigrokdecode`. (STATED: owner,
2026-12-02, "adoptia se face pe repo atins de migrare - nu pe componenta".)
Out of scope: Every other tree in `05_Software/`; `02_Tools/`; any source
change (adoption describes, it never changes source).
Constraints: One branch, `aegis/adopt-05-software`, cut from `master`
(STATED). Child sessions share this checkout. Only the orchestrating session
commits. No push. Child sessions do not edit `.agentic/context/*` or this
journal; the orchestrator reconciles those at close.
Success signals: Three child journals reach `done`; `check` reports no
errors over the whole tree.
Evidence: Repository sizes (OBSERVED, line counts of C/C++/Python):
`pulseview` ~43k own code plus vendored `pv/exprtk.hpp` (39k);
`libsigrok` ~185k, ~115k in 89 `src/hardware/` directories;
`libsigrokdecode` ~16k engine plus ~48k in 138 decoder directories.
Assumptions: Most upstream drivers and decoders have no automated tests and
no bench hardware here, so many requirements will have empty
`linked_tests` (INFERRED from `libsigrok/tests` and the two bench devices).
Unknowns: Whether open `TASK-4459b9f5` (stage build) overlaps these
repositories.
Decision-blocking questions: none
Proposed behaviors: none - adoption records existing behavior only.

## Components

- [x] pulseview - Qt GUI, whole repository; `05_Software/pulseview/**`
- [x] libsigrok - acquisition library, core, bindings and all drivers; `05_Software/libsigrok/**`
- [x] libsigrokdecode - decoder engine and all decoders; `05_Software/libsigrokdecode/**`

## Requirement coverage


## Design


## Log

- 2026-12-02 survey: journal opened
- 2026-12-02 survey: Open TASK-4459b9f5 (P0 governance, stage build) does not overlap the three repositories; existing requirements there are REQ-FUNC-f9a157d9 and REQ-PLAT-9e71afec, both on libsigrokdecode decoders, to be reconciled by that child.
- 2026-12-02 survey: DEVIATION survey: aegis init created a root assistant.md pointer; removed, not adopted - not requested, regenerable by init.
- 2026-12-02 survey: Surveys complete: TASK-736a1760 pulseview 16 components / 382 files, TASK-ccc346c1 libsigrok 25 / 468, TASK-3356bb22 libsigrokdecode 13 / 350; each child reports every file owned exactly once; all three paused for owner review of their lists.
- 2026-12-02 survey: Child finding accepted: the six 100BASE-FX decoders are ATK-Logic imports, not first-party, and the single PyEval_InitThreads call is already version-guarded; 00_Planning/Stack_Modernization_Assessment.md corrected.
- 2026-12-02 survey: DEVIATION components: characterization tests deferred for all three repositories - the post-adoption test backlog is the check list of requirements with empty linked_tests.
- 2026-12-02 survey: completed; next components (9 Done checklist item(s) left unticked)
- 2026-12-02 components: All three children adopted every agreed component: pulseview 16/16 (154 requirements), libsigrok 25/25 (244), libsigrokdecode 13/13 (85); 54 knowledge pages; each child is paused at close awaiting the owner.
- 2026-12-02 components: Context reconciled by the orchestrator (RULING-002): .agentic/context/project.md and environment.md populated from the surveyed checkout and the children's hand-off facts.
- 2026-12-02 components: completed; next close (9 Done checklist item(s) left unticked)
- 2026-12-02 close: completed; next done (2 Done checklist item(s) left unticked; review verdicts not both approved)

## Rulings

- RULING-001 | date=2026-12-02 | decision=Adopt whole repositories pulseview, libsigrok and libsigrokdecode; no other tree in 05_Software | reason=Owner: adoption applies to every repository the migration touches, in full, not to a component slice | source=user | supersedes=none
- RULING-002 | date=2026-12-02 | decision=One child adopt journal per repository (--parent TASK-6ec546a4), each run by its own session in this checkout on branch aegis/adopt-05-software; only the orchestrating session commits; children do not edit .agentic/context/* or this journal | reason=Owner asked for orchestrated sub-sessions on a single branch cut from master; separate journals avoid a shared-journal merge hotspot (adopt.md phase 2) | source=user | supersedes=none
- RULING-003 | date=2026-12-02 | decision=After the owner approves a repository's component list, its session adopts components back to back without a per-component owner pause; component lists and closing still wait for the owner | reason=Owner asked for the process to be as automated as possible | source=user | supersedes=none
- RULING-004 | date=2026-12-02 | decision=Owner approved all three child component lists as proposed: pulseview 16, libsigrok 25, libsigrokdecode 13; pulseview-resources and pulseview-docs get knowledge pages only, no requirements | reason=Owner reply 'Aprob toate' to the lists presented on 2026-12-02; the boundary-only default for resources/docs was stated with the lists and not objected to | source=user | supersedes=none
- RULING-005 | date=2026-12-02 | decision=Phase 2 runs in batches of up to five components per child-session turn; after each batch the orchestrator verifies and commits, then tells the child to continue | reason=Gives commit checkpoints and review points without per-component owner pauses (RULING-003) | source=technical | supersedes=none
- RULING-006 | date=2026-12-02 | decision=No new characterization tests in this adoption pass; untested behavior stays visible through empty linked_tests | reason=None of the three repositories' test suites is run by any 02_Tools script and building them needs the container builders; an unbuilt, unrun test would be unverified evidence | source=technical | supersedes=none
- RULING-007 | date=2026-12-02 | decision=Close the adoption | reason=Owner replied 'Închide adopția' on 2026-12-02 after reviewing the summary and findings presented by the orchestrating session | source=user | supersedes=none


## State

status: done
reported: close - completed
next: implementation guidance complete; commit, push and integration belong to the developer
must_read: .agentic/tasks/TASK-6ec546a4.md
changed: Adoption closed with owner agreement
evidence: aegis.py check --full: errors=0
issues: Suspected defects are logged as consolidated findings in the child journals, not yet opened as fix tasks; test backlog = 342 no-linked-tests warnings
spec_compliance:
implementation_quality:
review_round:

## Delivery report (2026-12-02)

- stage: close; type: adopt; branch: aegis/adopt-05-software
- requirements: none linked
- deviations: 2 recorded
  - survey: aegis init created a root assistant.md pointer; removed, not adopted - not requested, regenerable by init.
  - components: characterization tests deferred for all three repositories - the post-adoption test backlog is the check list of requirements with empty linked_tests.
- explicit review: enabled; spec_compliance=not recorded; implementation_quality=not recorded; review_round=not recorded
- diff vs task base 970cdd8: 544 file(s) changed, 21722 line(s) added
- checks: errors=0 warnings=341 notes=120
- checklist: 7/9 done; open: suspected defects logged as future tasks, with requirement prose reserved for agreed behavior; report appended and the owner agreed to close
- components: 3/3 adopted
