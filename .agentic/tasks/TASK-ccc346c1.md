# TASK-ccc346c1 - Adopt libsigrok

stage: survey
type: adopt
interaction: checkpoint
requirements:
parent: TASK-6ec546a4
branch: aegis/adopt-05-software
base: 970cdd89dad050276db99928a7583752891aabab
opened: 2026-12-02

Edit Frame, Requirement coverage and Design directly. Write State, Log and
Rulings with `python .agentic/aegis.py` (advance, pause, log, ruling, verdict);
end each session with `advance` or `pause`.

## Done checklist (current stage)

- [ ] component breakdown proposed and reviewed by the owner
- [ ] every agreed component has a knowledge page
- [ ] every knowledge page routes a request to owned source and focused tests,
      with boundaries and invariants derived from current evidence
- [ ] agreed component behaviors are covered by requirements; disputed
      behavior is recorded with evidence for owner clarification
- [ ] `linked_tests` point at the existing tests that verify them
- [ ] untested behaviors visible through requirement links and `check`, not
      duplicated line by line in the Log
- [ ] suspected defects logged as future tasks, with requirement prose
      reserved for agreed behavior
- [ ] `check` reports no errors over the whole tree
- [ ] report appended and the owner agreed to close

## Frame

Problem: `05_Software/libsigrok` is about to be touched by the stack
migration (glibmm-2.4 -> glibmm-2.68 + sigc++-3, and indirectly Qt 6 through
its PulseView consumer), yet it has no AEGIS knowledge page or requirement, so
the migration would start without a map or a regression baseline. (OBSERVED:
`python .agentic/aegis.py components` lists only `linux-build-tooling`;
STATED: parent `TASK-6ec546a4` Frame and RULING-001.)
Desired outcome: Every file of `05_Software/libsigrok` belongs to exactly one
`libsigrok-*` component with a knowledge page; component behavior is covered
by requirements; existing tests are linked; untested behavior is visible
through `check`.
Actors: Owner (approves the component list, closes); this adoption session
and its phase-2 successors; orchestrating session `TASK-6ec546a4` (commits,
reconciles `.agentic/context/*`). (STATED: parent RULING-002.)
Primary scenario: Survey (this session) -> owner agrees the component list ->
adopt components back to back without per-component pause (parent RULING-003)
-> close with `check` clean.
Examples: `libsigrok-bindings-cxx` page states that the public header
`libsigrokcxx.hpp` exposes `Glib::VariantBase` and `Glib::DateTime`, so its API
follows the glibmm ABI chosen at configure time.
Counterexamples: Adopting only `bindings/cxx`; changing any source or test;
one knowledge page per upstream driver.
In scope: Whole repository `05_Software/libsigrok/**`, 468 tracked files,
~216k lines including Doxyfiles and vendored minilzo. (OBSERVED: `git ls-files
05_Software/libsigrok | wc -l` = 468; per-file `wc -l` summed by
`coverage.py` in the session scratchpad.)
Out of scope: Source or test changes; `02_Tools/` (only its tests that
exercise libsigrok are linked, not adopted); `.agentic/context/*` and the
parent journal (STATED: parent RULING-002); `04_HardwareDocu/` (referenced as
protocol evidence for the two first-party drivers, not adopted).
Constraints: Branch `aegis/adopt-05-software` (OBSERVED: `git branch
--show-current`); shared checkout with two sibling sessions; no git writes;
only this journal is written in phase 1.
Success signals: Owner-approved component list; every component ticked with a
knowledge page; `check` reports no errors.
Evidence:
- OBSERVED: 89 driver directories under `src/hardware/`, each registered by
  one `SR_DRIVER(...)` line in `configure.ac` (lines 312-400) and in
  `Makefile.am`; `hantek-dso3062l` (`configure.ac:344`, `Makefile.am:441-443`)
  and `atk-dl16` (`configure.ac:345`, `Makefile.am:447-449`) are libusb drivers.
- OBSERVED: glibmm selection, `configure.ac:454-470`: probes `glibmm-2.4 >=
  2.32.0` first and only falls back to `glibmm-2.68 >= 2.68.0`; the result
  feeds `SR_GLIBMM_REQUIRES`, which `bindings/cxx/libsigrokcxx.pc.in` puts in
  `Requires:`. A missing glibmm silently disables the C++ bindings
  (`sr_cxx_missing`), and Python/Ruby/Java bindings require the C++ bindings
  (`configure.ac:515-621`).
- OBSERVED: `bindings/cxx/include/libsigrokcxx/libsigrokcxx.hpp:78` includes
  `<glibmm.h>`; the public API uses `Glib::VariantBase`,
  `Glib::VariantContainerBase` and `Glib::DateTime` (20 `Glib::` uses in the
  header, 26 in `classes.cpp`); lines 75-76 carry a warning suppression for
  glibmm's `std::auto_ptr`. SWIG layers also map Glib types (Python 27, Ruby
  71, Java 6, `bindings/swig` 7 `Glib::` uses).
- OBSERVED: project builders install `libglibmm-2.4-dev`
  (`02_Tools/build/build_linux.sh:158`,
  `02_Tools/build/images/dependencies.appimage.toml:30,85`); MXE pins glibmm
  2.66.2 (`02_Tools/build/images/Dockerfile.mingw:148-157`); the MXE build
  aborts when `libsigrokcxx.a` is missing (`build_windows_mxe.sh:276-290`).
- OBSERVED: libsigrok's own unit suite is `tests/main` (Check >= 0.9.4,
  `Makefile.am:882-903`, `configure.ac:177`), 16 files / ~3.5k lines covering
  core, version, device, driver list/init, session, trigger, analog, strutil,
  conversion, input (all + binary), output and transform. No test drives any
  hardware driver's protocol. `tests/driver_all.c` keeps its samplerate test
  under `#if 0` ("TODO: Currently broken").
- OBSERVED: no `02_Tools` script runs libsigrok's `make check` (grep for
  `make check` in `02_Tools/build` and `02_Tools/test`: no hits).
- OBSERVED: `02_Tools` checks touching libsigrok only assert that the staged
  `sigrok-cli -L` lists `hantek-dso3062l` and `atk-dl16`:
  `02_Tools/build/verify_linux_stage.sh:35-49` (device probe not a hard gate),
  `02_Tools/test/appimage_runtime_smoke.sh:69-70`,
  `02_Tools/test/arm64_appimage_runtime_smoke.sh:34-35,81-82`,
  `02_Tools/test/linux_package_gate_test.sh:42-66` (gate logic with stubs),
  `02_Tools/test/dependency_contract_test.sh:92` (fixture value only).
- OBSERVED: version `0.6.0`, library version `4:0:0` (`configure.ac:24,71`).
  Upstream base `e0c6fcfd` plus the two drivers, folded from submodule commit
  `c2a12ec` (commit `951b32c` message); neither object exists in this
  repository (`git cat-file -t` fails), and the lock no longer lists
  libsigrok (`02_Tools/upstream/upstreams.lock.toml:15-28`, mirrors deleted
  2026-08-19).
- OBSERVED: `src/minilzo/` is vendored third-party LZO code, used by
  `src/input/stf.c` and referenced by `src/backend.c`; `src/scpi/vxi.x` is the
  rpcgen source of the checked-in `vxi_clnt.c`/`vxi_xdr.c`/`vxi.h` and is the
  only source-like file not listed in `Makefile.am`.
- OBSERVED: first-party protocol notes: `04_HardwareDocu/Hantek_DSO3062L/`
  (`Protocol_Reference.md`, `Command_Catalogue.md`, vendor SDK and manual) and
  `04_HardwareDocu/ATK_DL16/Protocol_Extraction.md`.
Assumptions:
- INFERRED (from the 89 drivers, the empty driver test coverage above and the
  two bench devices): every upstream driver requirement will have empty
  `linked_tests`; driver pages describe the driver pattern of the group and
  per-driver deltas rather than per-driver requirement sets.
- INFERRED (from `libsigrokcxx.hpp` exposing Glib types and the pc file
  `Requires:`): switching to glibmm-2.68 changes the libsigrokcxx API/ABI seen
  by PulseView; both must be built against the same glibmm.
Unknowns:
- UNKNOWN: which core (non-driver) files differ from upstream `e0c6fcfd`; the
  pre-fold history, including `92b76c7` "logic channel indexing fix", lives
  only in the deleted mirror.
- UNKNOWN: whether the Python/Ruby/Java bindings are actually built or shipped
  by any project build (`build_linux.sh` calls `./configure` with no binding
  flags; the outcome depends on builder packages).
- UNKNOWN: whether `tests/main` currently passes in any project builder.
Decision-blocking questions: none for the survey; the component list itself
waits for the owner (adopt.md phase 1 step 4).
Proposed behaviors: none - adoption records existing behavior only.

## Components

Every tracked file belongs to exactly one component (OBSERVED: `coverage.py`
in the session scratchpad matched 468/468 files, 0 missing, 0 duplicates).
Paths are relative to `05_Software/libsigrok/`. Line counts are `wc -l`
totals including headers. "Tests" lists existing automated tests; "none"
means no test exercises the component.

- [ ] libsigrok-core-api - public C API, context init/backend, log, error, version, resource, driver registry, device and hwdriver config layer, std/sw_limits helpers, internal header; `include/libsigrok/*`, `src/libsigrok-internal.h`, `src/{backend,device,hwdriver,drivers,driver_list_start,driver_list_stop,error,log,version,resource,fallback,std,sw_limits}.c`, test harness; ~10.5k; tests: `tests/{main,lib,core,version,device,driver_all}.c`, `tests/lib.h`
- [ ] libsigrok-session-data - session lifecycle and datafeed, session file (.sr) loading via session driver, triggers and soft trigger, analog encoding, string and conversion utilities; `src/{session,session_driver,session_file,soft-trigger,trigger,analog,strutil,conversion,binary_helpers,crc}.c`; ~7.9k; tests: `tests/{session,trigger,analog,strutil,conv}.c`
- [ ] libsigrok-input-core - input module framework, feed queue and generic formats; `src/input/{input,feed_queue,binary,null,raw_analog,wav,csv,vcd,chronovu_la8}.c`; ~6.6k; tests: `tests/{input_all,input_binary}.c`
- [ ] libsigrok-input-formats - vendor-tool and synthetic input formats; `src/input/{protocoldata,saleae,logicport,stf,isf,trace32_ad}.c`; ~9.1k; tests: `tests/input_all.c` (registry only)
- [ ] libsigrok-output-transform - output modules (srzip, vcd, csv, wav, ascii, bits, hex, ols, wavedrom, analog, binary, chronovu_la8, null) and transform modules; `src/output/*`, `src/transform/*`; ~6.0k; tests: `tests/{output_all,transform_all}.c`
- [ ] libsigrok-transport-comm - serial core and backends (libserialport, HID incl. bu86x/ch9325/cp2110/victor, Bluetooth/BLE, raw TCP), BlueZ, TCP, USB, EZ-USB firmware upload, Modbus; `src/{serial,serial_libsp,serial_bt,serial_tcpraw,tcp,usb,ezusb}.c`, `src/serial_hid*`, `src/bt/*`, `src/modbus/*`; ~8.4k; tests: none
- [ ] libsigrok-transport-scpi - SCPI core and transports (serial, TCP/raw, USBTMC, VISA, GPIB, VXI-11 with rpcgen sources); `src/scpi.h`, `src/scpi/*`; ~4.7k; tests: none
- [ ] libsigrok-vendored-minilzo - vendored third-party miniLZO, described only as a boundary (license, version, users), not adopted line by line; `src/minilzo/*`; ~10.9k; tests: none (upstream `testmini.c` is not built)
- [ ] libsigrok-meter-parsers - table-driven meter protocol parsers (DMM, LCR, scale) and the generic drivers that dispatch to them; `src/dmm/*`, `src/lcr/*`, `src/scale/*`, `src/hardware/{serial-dmm,serial-lcr,uni-t-dmm,kern-scale}/*`; ~14.6k; tests: none
- [ ] libsigrok-bindings-cxx - libsigrokcxx C++ API (glibmm-based), enum generator, pkg-config file, Doxygen config; `bindings/cxx/*`; ~5.7k (2.5k Doxyfile); tests: none in libsigrok (consumed by PulseView)
- [ ] libsigrok-bindings-swig - SWIG layer and Python, Ruby and Java bindings on top of libsigrokcxx; `bindings/{swig,python,ruby,java}/*`; ~7.1k (5.0k Doxyfiles); tests: none
- [ ] libsigrok-build-packaging - autotools build (driver selection, dependency probes incl. glibmm, binding enablement), m4 macros, pkg-config, Doxygen configs, udev rules, MIME/icon assets, project docs; `configure.ac`, `Makefile.am`, `m4/*`, `autogen.sh`, `libsigrok.pc.in`, `.gitignore`, `Doxyfile`, `Doxyfile_internal`, `README`, `README.devices`, `HACKING`, `NEWS`, `ChangeLog`, `AUTHORS`, `COPYING`, `contrib/*`; ~12.2k (5.1k Doxyfiles); tests: none in libsigrok; `02_Tools/build/verify_linux_stage.sh` and `02_Tools/test/linux_package_gate_test.sh` check the staged driver list
- [ ] libsigrok-driver-hantek-dso3062l - first-party Hantek DSO-3062L oscilloscope/MSO driver (libusb), bench-verified; `src/hardware/hantek-dso3062l/*`; ~3.0k; tests: driver presence only (`02_Tools/build/verify_linux_stage.sh`, `02_Tools/test/appimage_runtime_smoke.sh`, `02_Tools/test/arm64_appimage_runtime_smoke.sh`); evidence `04_HardwareDocu/Hantek_DSO3062L/`
- [ ] libsigrok-driver-atk-dl16 - first-party ALIENTEK ATK DL16 logic analyzer driver with PWM generators (libusb), bench-verified; `src/hardware/atk-dl16/*`; ~1.9k; tests: driver presence only (same three scripts); evidence `04_HardwareDocu/ATK_DL16/Protocol_Extraction.md`
- [ ] libsigrok-driver-demo - demo driver (synthetic logic and analog patterns), the only driver usable without hardware; `src/hardware/demo/*`; ~1.5k; tests: `tests/driver_all.c` (init only; samplerate test disabled)
- [ ] libsigrok-drivers-la-usb-fx2 - USB logic analyzers built on FX2/FPGA firmware loaders; `src/hardware/{fx2lafw,dreamsourcelab-dslogic,saleae-logic16,saleae-logic-pro,greatfet,microchip-pickit2,lecroy-logicstudio}/*`; ~11.4k; tests: none
- [ ] libsigrok-drivers-la-usb-vendor - USB logic analyzers with vendor protocols; `src/hardware/{kingst-la2016,hantek-4032l,sysclk-lwla,sysclk-sla5032,zeroplus-logic-cube,ikalogic-scanalogic2}/*`; ~12.3k; tests: none
- [ ] libsigrok-drivers-la-ftdi-serial-net - FTDI, serial, sysfs and network logic analyzers; `src/hardware/{asix-sigma,chronovu-la,ftdi-la,ikalogic-scanaplus,pipistrello-ols,openbench-logic-sniffer,beaglelogic,ipdbg-la,asix-omega-rtm-cli}/*`; ~12.1k; tests: none
- [ ] libsigrok-drivers-scope-scpi - SCPI oscilloscopes; `src/hardware/{rigol-ds,hameg-hmo,siglent-sds,yokogawa-dlm,lecroy-xstream,gwinstek-gds-800}/*`; ~11.2k; tests: none
- [ ] libsigrok-drivers-scope-direct - USB, parallel-port and serial oscilloscopes/MSOs (upstream); `src/hardware/{hantek-dso,hantek-6xxx,hung-chang-dso-2100,link-mso19,raspberrypi-pico}/*`; ~7.8k; tests: none
- [ ] libsigrok-drivers-scpi-instruments - non-scope SCPI/GPIB instruments: power supplies, DMMs, generators, load, switch; `src/hardware/{scpi-pps,scpi-dmm,rigol-dg,siglent-sdl10x0,fluke-45,hp-3457a,hp-3478a,hp-59306a,rohde-schwarz-sme-0x}/*`; ~10.9k; tests: none
- [ ] libsigrok-drivers-psu-load - serial/Modbus power supplies and electronic loads; `src/hardware/{maynuo-m97,rdtech-dps,korad-kaxxxxp,manson-hcs-3xxx,atten-pps3xxx,conrad-digi-35-cpu,gwinstek-gpd,gwinstek-psp,motech-lps-30x,arachnid-labs-re-load-pro,itech-it8500,zketech-ebd-usb}/*`; ~10.8k; tests: none
- [ ] libsigrok-drivers-dmm - multimeters with dedicated drivers (serial, USB, BLE); `src/hardware/{agilent-dmm,fluke-dmm,gmc-mh-1x-2x,norma-dmm,uni-t-ut181a,mooshimeter-dmm}/*`; ~12.1k; tests: none
- [ ] libsigrok-drivers-sensors - thermometers, data loggers and sound level meters; `src/hardware/{appa-55ii,center-3xx,mic-985xx,mastech-ms6514,uni-t-ut32x,lascar-el-usb,testo,cem-dt-885x,colead-slm,kecheng-kc-330b,pce-322a,tondaj-sl-814}/*`; ~8.5k; tests: none
- [ ] libsigrok-drivers-energy-relay-misc - energy/power meters, frequency counter, relays/switches and a signal generator; `src/hardware/{baylibre-acme,bkprecision-1856d,atorch,rdtech-tc,rdtech-um,teleinfo,dcttech-usbrelay,icstation-usbrelay,devantech-eth008,juntek-jds6600}/*`; ~8.7k; tests: none

## Requirement coverage


## Design


## Log

- 2026-12-02 survey: journal opened
- 2026-12-02 survey: Survey finding: libsigrok's own Check suite (tests/main, 16 files) is not run by any 02_Tools build or test script, no test exercises any driver protocol (first-party drivers are gated only by sigrok-cli -L presence in verify_linux_stage.sh and the AppImage smokes), and tests/driver_all.c keeps its samplerate test disabled ('TODO: Currently broken'). The migration therefore has no automated regression baseline for libsigrok beyond the driver list.
- 2026-12-02 survey: Survey finding: upstream base e0c6fcfd and pre-fold submodule commit c2a12ec (named in 951b32c) are absent from this repository and the mirror holding them was deleted (upstreams.lock.toml:15-28), so the set of non-driver files changed against upstream, including the 'logic channel indexing fix' of 92b76c7, cannot be established mechanically here.
- 2026-12-02 Survey: proposed 25 libsigrok-* components covering all 468 tracked files exactly once (scratchpad coverage.py: 0 missing, 0 duplicates); largest libsigrok-meter-parsers ~14.6k lines.

## Rulings


## State

status: waiting
reported: survey - paused
next: Review the component list: split, merge, rename or drop?
must_read: .agentic/tasks/TASK-ccc346c1.md, .agentic/steps/adopt.md
changed: Created .agentic/tasks/TASK-ccc346c1.md: Frame with evidence labels and 25-item Components checklist for 05_Software/libsigrok
evidence: git branch --show-current (exit 0, aegis/adopt-05-software); aegis.py components (exit 0); git ls-files 05_Software/libsigrok (468 files); python -I coverage.py (exit 0, 468/468 covered, 0 duplicates)
issues: libsigrok make check not run by any project script; no driver protocol tests; upstream base e0c6fcfd and pre-fold history unreachable; binding build status (Python/Ruby/Java) unknown
spec_compliance:
implementation_quality:
review_round:
