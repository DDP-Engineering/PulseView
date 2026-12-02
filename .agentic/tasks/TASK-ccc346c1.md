# TASK-ccc346c1 - Adopt libsigrok

stage: components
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

- [x] component breakdown proposed and reviewed by the owner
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

- [x] libsigrok-core-api - public C API, context init/backend, log, error, version, resource, driver registry, device and hwdriver config layer, std/sw_limits helpers, internal header; `include/libsigrok/*`, `src/libsigrok-internal.h`, `src/{backend,device,hwdriver,drivers,driver_list_start,driver_list_stop,error,log,version,resource,fallback,std,sw_limits}.c`, test harness; ~10.5k; tests: `tests/{main,lib,core,version,device,driver_all}.c`, `tests/lib.h`
- [x] libsigrok-session-data - session lifecycle and datafeed, session file (.sr) loading via session driver, triggers and soft trigger, analog encoding, string and conversion utilities; `src/{session,session_driver,session_file,soft-trigger,trigger,analog,strutil,conversion,binary_helpers,crc}.c`; ~7.9k; tests: `tests/{session,trigger,analog,strutil,conv}.c`
- [x] libsigrok-input-core - input module framework, feed queue and generic formats; `src/input/{input,feed_queue,binary,null,raw_analog,wav,csv,vcd,chronovu_la8}.c`; ~6.6k; tests: `tests/{input_all,input_binary}.c`
- [x] libsigrok-input-formats - vendor-tool and synthetic input formats; `src/input/{protocoldata,saleae,logicport,stf,isf,trace32_ad}.c`; ~9.1k; tests: `tests/input_all.c` (registry only)
- [x] libsigrok-output-transform - output modules (srzip, vcd, csv, wav, ascii, bits, hex, ols, wavedrom, analog, binary, chronovu_la8, null) and transform modules; `src/output/*`, `src/transform/*`; ~6.0k; tests: `tests/{output_all,transform_all}.c`
- [x] libsigrok-transport-comm - serial core and backends (libserialport, HID incl. bu86x/ch9325/cp2110/victor, Bluetooth/BLE, raw TCP), BlueZ, TCP, USB, EZ-USB firmware upload, Modbus; `src/{serial,serial_libsp,serial_bt,serial_tcpraw,tcp,usb,ezusb}.c`, `src/serial_hid*`, `src/bt/*`, `src/modbus/*`; ~8.4k; tests: none
- [x] libsigrok-transport-scpi - SCPI core and transports (serial, TCP/raw, USBTMC, VISA, GPIB, VXI-11 with rpcgen sources); `src/scpi.h`, `src/scpi/*`; ~4.7k; tests: none
- [x] libsigrok-vendored-minilzo - vendored third-party miniLZO, described only as a boundary (license, version, users), not adopted line by line; `src/minilzo/*`; ~10.9k; tests: none (upstream `testmini.c` is not built)
- [x] libsigrok-meter-parsers - table-driven meter protocol parsers (DMM, LCR, scale) and the generic drivers that dispatch to them; `src/dmm/*`, `src/lcr/*`, `src/scale/*`, `src/hardware/{serial-dmm,serial-lcr,uni-t-dmm,kern-scale}/*`; ~14.6k; tests: none
- [x] libsigrok-bindings-cxx - libsigrokcxx C++ API (glibmm-based), enum generator, pkg-config file, Doxygen config; `bindings/cxx/*`; ~5.7k (2.5k Doxyfile); tests: none in libsigrok (consumed by PulseView)
- [x] libsigrok-bindings-swig - SWIG layer and Python, Ruby and Java bindings on top of libsigrokcxx; `bindings/{swig,python,ruby,java}/*`; ~7.1k (5.0k Doxyfiles); tests: none
- [x] libsigrok-build-packaging - autotools build (driver selection, dependency probes incl. glibmm, binding enablement), m4 macros, pkg-config, Doxygen configs, udev rules, MIME/icon assets, project docs; `configure.ac`, `Makefile.am`, `m4/*`, `autogen.sh`, `libsigrok.pc.in`, `.gitignore`, `Doxyfile`, `Doxyfile_internal`, `README`, `README.devices`, `HACKING`, `NEWS`, `ChangeLog`, `AUTHORS`, `COPYING`, `contrib/*`; ~12.2k (5.1k Doxyfiles); tests: none in libsigrok; `02_Tools/build/verify_linux_stage.sh` and `02_Tools/test/linux_package_gate_test.sh` check the staged driver list
- [x] libsigrok-driver-hantek-dso3062l - first-party Hantek DSO-3062L oscilloscope/MSO driver (libusb), bench-verified; `src/hardware/hantek-dso3062l/*`; ~3.0k; tests: driver presence only (`02_Tools/build/verify_linux_stage.sh`, `02_Tools/test/appimage_runtime_smoke.sh`, `02_Tools/test/arm64_appimage_runtime_smoke.sh`); evidence `04_HardwareDocu/Hantek_DSO3062L/`
- [x] libsigrok-driver-atk-dl16 - first-party ALIENTEK ATK DL16 logic analyzer driver with PWM generators (libusb), bench-verified; `src/hardware/atk-dl16/*`; ~1.9k; tests: driver presence only (same three scripts); evidence `04_HardwareDocu/ATK_DL16/Protocol_Extraction.md`
- [x] libsigrok-driver-demo - demo driver (synthetic logic and analog patterns), the only driver usable without hardware; `src/hardware/demo/*`; ~1.5k; tests: `tests/driver_all.c` (init only; samplerate test disabled)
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
- 2026-12-02 survey: Owner approved the 25-component list as proposed (parent RULING-004, relayed by the orchestrating session); no boundary changes.
- 2026-12-02 survey: DEVIATION components: no characterization tests are written in this pass; untested behavior keeps empty linked_tests - parent RULING-006 (no libsigrok test suite is run by any 02_Tools script, so a new unrun test would be unverified evidence); cost: the post-adoption test backlog stays as check warnings.
- 2026-12-02 survey: completed; next components (9 Done checklist item(s) left unticked)
- 2026-12-02 components: Adopted libsigrok-core-api: .agentic/knowledge/libsigrok-core-api.md; 12 active requirements (REQ-FUNC-08ef749a, REQ-REL-0e3b7301, REQ-FUNC-43ddf944, REQ-REL-83d7515a, REQ-DATA-06fedcc9, REQ-FUNC-42cc892f, REQ-FUNC-a7b3fb45, REQ-FUNC-58ec1150, REQ-DATA-27a75c31, REQ-FUNC-9d40bcfc, REQ-FUNC-a77099cc, REQ-FUNC-608a1363); 5 linked to tests/core.c, device.c, version.c, driver_all.c.
- 2026-12-02 components: Finding libsigrok-core-api (suspected defects, not fixed): sr_config_set leaks the sunk GVariant when check_key fails (src/hwdriver.c:881,892 returns before the unref at 898) and sinks a NULL value before its NULL check (881 vs 883); check_key reads uint64 before the type check (hwdriver.c:752,761 vs 893); sr_dev_channel_enable does not roll back channel->enabled when the driver refuses although its comment says so (src/device.c:155-162); sr_dev_inst_connid_get documents a caller-owned copy but returns the cached pointer (device.c:866-867,938); sr_next_enabled_channel loops forever when no channel is enabled (device.c:186-192); sw_limits uses > in check but >= in get_remain for the time limit (src/sw_limits.c:163,243); std_gvar_tuple_rational passes signed numerators to g_variant_new_uint64 (src/std.c:624); sr_init leaks the driver list on late failure (src/backend.c:578,644-646). Test gaps: tests/driver_all.c samplerate test is under #if 0 and would not compile (undeclared sr_ctx, driver_all.c:57); tests/lib.c samplerate helpers treat driver->context as a GSList (lib.c:100,119); no tests for sr_config_*, sr_dev_open/close, sr_strerror*, log callbacks, resource hooks, std_gvar_*, sw_limits.
- 2026-12-02 components: Adopted libsigrok-session-data: .agentic/knowledge/libsigrok-session-data.md; 17 active requirements (REQ-FUNC-702130cb, REQ-REL-057042e1, REQ-REL-65fa936f, REQ-FUNC-3ef224ec, REQ-DATA-bf4a993d, REQ-FUNC-01f962e8, REQ-FUNC-1a3f06af, REQ-FUNC-f1f1af7c, REQ-DATA-6830d60d, REQ-FUNC-bc9828bb, REQ-DATA-942b3109, REQ-DATA-784f0bf3, REQ-FUNC-e701c61a, REQ-FUNC-18a176e7, REQ-FUNC-0bec3d6b, REQ-FUNC-2e5eb2bc, REQ-DATA-f93f2083); 12 linked to tests/session.c, trigger.c, analog.c, strutil.c, conv.c. tests/conv.c verifies the endian helpers declared in src/libsigrok-internal.h (a core-api file); its requirement is recorded under session-data, where the test lives.
- 2026-12-02 components: Finding libsigrok-session-data (suspected defects, not fixed): sr_packet_copy for META passes the NULL meta_copy->config as foreach user data (src/session.c:1525-1527), so copy_src writes through NULL; sr_packet_copy for LOGIC copies length*unitsize bytes although length is already in bytes (session.c:1537,1542), over-reading by unitsize; FRAME_BEGIN/END are unhandled in copy/free (session.c:1569-1571,1618-1619); sr_parse_sizestring skips one character after a fractional part, so 1.5k parses as 1 (src/strutil.c:1213-1215,1244, inferred from trace); sr_parse_period/voltage return SR_OK without setting *q when there is no suffix (strutil.c:1334-1379); sr_session_load leaves a half-built session on failure (src/session_file.c:240,393); the soft trigger counts edge-match evaluations instead of samples (src/soft-trigger.c:147,157) and misaligns after a rewind for unitsize>1 (231-233); sr_a2l_* ignores unitsize, byte order and scale/offset of float data (src/conversion.c:55-56,93-94); sr_transform_free never unlinks the instance from session->transforms (src/transform/transform.c:272-285 vs session.c:1154). Untested: start/run/stop, sr_session_send, packet copy, session files, soft trigger, conversion, binary helpers, CRC, sr_parse_sizestring/period/voltage.
- 2026-12-02 components: Adopted libsigrok-input-core: .agentic/knowledge/libsigrok-input-core.md; 12 active requirements (REQ-FUNC-43d95c39, REQ-REL-fda7842c, REQ-FUNC-9bc4ad87, REQ-DATA-ffc1f4da, REQ-REL-c911ce3e, REQ-DATA-80248aac, REQ-DATA-9185ade7, REQ-DATA-d6927c58, REQ-DATA-859af521, REQ-DATA-f4058ab0, REQ-REL-f627c17f, REQ-REL-98c712ee); only REQ-FUNC-43d95c39 is linked (input_all.c, input_binary.c).
- 2026-12-02 components: Finding libsigrok-input-core: the data checks in tests/input_binary.c never run - sr_input_dev_inst_get is called before any data is sent and returns NULL (input_binary.c:215), sr_session_dev_add(session, NULL) fails unchecked (219), the single sr_input_send only marks the instance ready, and sr_input_end is never called (221-223); the tests prove only lookup, instance creation and SR_OK from send, so data-level requirements stay unlinked. Suspected defects: raw_analog cleanup unrefs the static option defaults without resetting them (src/input/raw_analog.c:265-268 vs get_options at 247), a use-after-free on the next instance; wav can continue with offset -1 when the data chunk is not found in a small buffer (src/input/wav.c:265-277); a CSV timestamp column overrides a user samplerate (csv.c:279-280,986), and the file comment says header is off by default while the default is TRUE (csv.c:79-81 vs 1837); CSV initial_receive drops one character (csv.c:1514); VCD get_int_val shifts a promoted int by up to 56 bits (vcd.c:1216); the scan functions do not check sr_input_new for NULL (input.c:433-434,540-541).
- 2026-12-02 components: Adopted libsigrok-input-formats: .agentic/knowledge/libsigrok-input-formats.md; 10 active requirements (REQ-FUNC-c3294045, REQ-FUNC-7af9a86b, REQ-FUNC-68e95994, REQ-DATA-39e2782e, REQ-DATA-182bd600, REQ-DATA-9c5e41ff, REQ-REL-3b51b804, REQ-DATA-e770a0e4, REQ-DATA-bcff9946, REQ-DATA-7fb33d7b); none linked, no test reaches these modules. Saleae Logic 2 analog has no requirement because its announced samplerate ignores down_sample (suspected defect below).
- 2026-12-02 components: Finding libsigrok-input-formats (suspected defects; parsing of untrusted files deserves a later security task): logicport enables no wire without an AcquiredChannelList because wires_enabled &= ~all_mask keeps only bits above the channel count (src/input/logicport.c:965-967), and its cleanup double-frees channels owned by the sdi (1127); saleae Logic 1 analog compares the channel index with samples_per_channel (saleae.c:805), Logic 2 analog ignores down_sample (832-836,650), and wordsize offers 64 while parse_header rejects more than 32 bits (1185-1187 vs 524-527); isf adds 10 to the confidence for a .isf name although lower wins (isf.c:486-494), reads data[bytnr] in the LSB loop (568,583) and accepts BYT_NR 0 (374,703-704); protocoldata miso-then-mosi never sets taken (protocoldata.c:1754-1758), frees g_strdup memory with free() (2734,2752) and has no cleanup callback (leaks); trace32_ad reads buf->str[len-1] on an empty buffer (731), indexes channels[12][17] with unchecked file values (683-714) and has no cleanup; stf shifts 1U<<input_id unchecked and overruns a 2-byte unit buffer with more than 16 traces (stf.c:315-317,592,617).
- 2026-12-02 components: Adopted libsigrok-output-transform: .agentic/knowledge/libsigrok-output-transform.md; 11 active requirements (REQ-FUNC-6854b01d, REQ-REL-ecb66af1, REQ-DATA-820ab4f1, REQ-DATA-bb10358d, REQ-FUNC-0c1cd3a6, REQ-DATA-fc97e338, REQ-FUNC-b6e1d313, REQ-DATA-b3867f4a, REQ-FUNC-3d58fb06, REQ-FUNC-9f0dc71f, REQ-FUNC-e9bd9d1d); 2 linked to tests/output_all.c and transform_all.c (registry only). Invert on analog packets swaps the scale numerator and denominator (a reciprocal); it has no requirement until the owner confirms the intended semantics.
- 2026-12-02 components: Finding libsigrok-output-transform (suspected defects, not fixed): the scale transform's default factor is built from pointers, g_variant_new("(xt)", &p, &q) (src/transform/scale.c:95-100), so a scale transform without an explicit factor corrupts analog scaling; wav cleanup unrefs the static scale default without resetting it (src/output/wav.c:355), a use-after-free on a second WAV export; csv computes pkt_snums = length/length (csv.c:686-687) and frees the wrong label strings (438-440); sr_transform_new appends NULL to session->transforms when init fails (transform.c:252-262), which sr_session_send then dereferences; vcd divides by a zero samplerate (vcd.c:326-331); bits, hex, ols and invert loop with i <= length - unitsize in unsigned arithmetic and wrap on short packets (bits.c:158, hex.c:163, ols.c:121, invert.c:43; invert writes out of bounds); wavedrom cleanup never frees index 0 and can emit a trailing comma (wavedrom.c:188,60-65); srzip reopens and rewrites the archive on every 4 MiB flush (inferred O(n^2) I/O).
- 2026-12-02 components: Adopted libsigrok-transport-comm: .agentic/knowledge/libsigrok-transport-comm.md; 11 active requirements (REQ-FUNC-d1fc0abd, REQ-FUNC-70cc47c7, REQ-REL-3c97d1c1, REQ-FUNC-5e154025, REQ-FUNC-574cd868, REQ-FUNC-20ea9f4a, REQ-FUNC-cfdfde3e, REQ-FUNC-7f5d7011, REQ-DATA-96fded0e, REQ-PLAT-2ba4bd26, REQ-DATA-8216f23e); none linked, no test reaches these files. The serialcomm parity mapping and blocking-read timeouts have no requirement because of the suspected defects below.
- 2026-12-02 components: Finding libsigrok-transport-comm (suspected defects, not fixed; high impact first): serialcomm parity is swapped on libserialport ports - serial_set_paramstr stores SP_PARITY_EVEN (=2) for 'e' and SP_PARITY_ODD (=1) for 'o' (src/serial.c:651-655; enum src/libsigrok-internal.h:1784-1786), but the libserialport backend and the serial_set_params doc map 1 to even and 2 to odd (src/serial_libsp.c:253-257, src/serial.c:522), so '7o1' programs even parity and '8e1' odd while the CP2110 backend maps correctly; every serial-dmm model with 7o1/7e1 serialcomm is affected - confirm on hardware before fixing. Also: an option without '=' such as '9600/8n1/rts' dereferences NULL (serial.c:671-698); tcp-raw blocking reads ignore the timeout and can loop forever when the peer closes (serial_tcpraw.c:276-310, tcp.c:359-362) and tcp_dev is never freed; HID auto-search and sn= lookups re-wrap full hid/<chip>/<path> names as raw paths and cannot open a device (serial_hid.c:281-284,977,1029; inferred); hci_inquiry failure makes rsp_count (size_t)-1 and reads past info (bt/bt_bluez.c:636-640); ezusb_upload_firmware leaks the libusb handle on every error path (ezusb.c:117-139); usb.c ignores libusb_get_device_list failure (usb.c:415); Modbus RTU writes and compares the CRC in host byte order (modbus_serial_rtu.c:101,146-150); tcp.c:109 FD_ISSET(fd, rfds) misses '&' in select-only builds; HID and BT sources share fd -1 keys (serial_hid.c:499, serial_bt.c:873). Dependency risks (inferred): stock libusb returns NULL from libusb_get_pollfds on Windows and libusb_os_handle is not a stock type (usb.c:36-38,264-268), so the Windows build relies on a patched libusb; hidapi >= 0.10 macOS DevSrvsID paths and newer libusb-backend paths are rejected by get_hidapi_path_copy (serial_hid.c:111-141); BlueZ access uses legacy raw HCI calls.
- 2026-12-02 components: Adopted libsigrok-transport-scpi: .agentic/knowledge/libsigrok-transport-scpi.md; 10 active requirements (REQ-FUNC-41d1ed29, REQ-DATA-32f418f0, REQ-DATA-c9ce663b, REQ-DATA-69ffa822, REQ-FUNC-61cde776, REQ-REL-af545e19, REQ-REL-51c97fb0, REQ-PLAT-3842755a, REQ-PLAT-0493b64a, REQ-FUNC-cdd3c453); none linked, no test references SCPI.
- 2026-12-02 components: Finding libsigrok-transport-scpi (suspected defects, not fixed): sr_scpi_cmd and sr_scpi_cmd_resp return with scpi_mutex still locked when the channel-select send fails (src/scpi/scpi.c:1314-1325 and 1359-1370), deadlocking the next locked call; scpi_visa_free g_frees its priv, which sr_scpi_free frees again (scpi_visa.c:160-163 vs scpi.c:606-607); sr_scpi_get_block returns SR_OK with NULL data for a zero-length block (scpi.c:1081-1084) and SR_OK with partial data on a data-phase timeout (1104-1106); block length digits parsed with sr_atol accept a sign, so '#2-1' passes a negative length to g_string_set_size (scpi.c:1078-1093); VXI ignores the instrument name from the conn string and always links inst0 (scpi_vxi.c:59,82), never checks Create_LinkResp.error, and truncates writes above max_send_size while returning SR_OK (145-162); USBTMC open is not undone on error paths so a later open returns SR_OK without claiming the interface (scpi_usbtmc_libusb.c:306-413); the device-supplied USBTMC TransferSize is signed and can go negative into memcpy (464-472,642-644); VISA read_complete returns SR_ERR, which the caller treats as complete (scpi_visa.c:140-143); sr_scpi_send reads buf[-1] for an empty command (scpi.c:161). vxi.x is not in Makefile.am or EXTRA_DIST; the generated vxi.h/vxi_clnt.c/vxi_xdr.c carry hand edits that a rpcgen rerun would drop. VXI depends on libtirpc now that glibc lacks Sun RPC; VISA detection only finds librevisa.
- 2026-12-02 components: Adopted libsigrok-vendored-minilzo: boundary page .agentic/knowledge/libsigrok-vendored-minilzo.md (miniLZO 2.10, GPL-2.0-or-later, users src/backend.c lzo_init/lzo_version_string and src/input/stf.c lzo1x_decompress_safe); no requirements, as agreed for third-party code.
- 2026-12-02 components: Adopted libsigrok-meter-parsers: .agentic/knowledge/libsigrok-meter-parsers.md; 12 active requirements (REQ-FUNC-aae75cc8, REQ-REL-05644f1d, REQ-DATA-bd944967, REQ-DATA-fc8f9446, REQ-DATA-9de0f439, REQ-DATA-bec44fb6, REQ-FUNC-708a79f3, REQ-REL-7a777fbb, REQ-FUNC-1ad0588e, REQ-FUNC-5ad59219, REQ-DATA-5fba0122, REQ-FUNC-81ef59a1); none linked. Counted entries: serial-dmm 69, uni-t-dmm 27, serial-lcr 6, kern-scale 1.
- 2026-12-02 components: Finding libsigrok-meter-parsers (suspected defects, not fixed): bm85x_parse_payload computes text_len = l - PKT_BFUNC_LEN without a lower bound and memcpys into char text_buf[15] (src/dmm/bm85x.c:332-334), a stack overflow for a checksum-valid payload shorter than 4 bytes; es519xx indexes a 2-element compound literal with the range index when VBAR is set (es519xx.c:178-183); uni-t-dmm takes the data-byte count from the low nibble (up to 15) of an 8-byte chunk (hardware/uni-t-dmm/protocol.c:238-240) and sends samples with mq 0 and for disabled channels (87-95), has a NULL config_get while advertising GET, and a TODO dev_close; m2110 numeric packets cannot validate because sr_atof_ascii needs the whole unterminated buffer (dmm/m2110.c:47, inferred); ms2115b and mm38xr return INFINITY before setting mq, so serial-dmm drops overloads (ms2115b.c:331-334, mm38xr.c:357-360, inferred); kern-scale always consumes 15 bytes and misaligns 14-byte streams (hardware/kern-scale/protocol.c:90-92, inferred); serial-lcr creates every channel with index 0 (hardware/serial-lcr/api.c:166); serial-dmm writes scan-time hooks and state into the shared static model descriptor and never frees bm52x state (api.c:129-167), and leaks or leaves the port open on scan error paths (79-118); vc870 validation is effectively CR/LF only (vc870.c:385-402); serial-dmm accepts LIMIT_FRAMES but only counts samples.
- 2026-12-02 components: Adopted libsigrok-bindings-cxx: .agentic/knowledge/libsigrok-bindings-cxx.md; 10 active requirements (REQ-REL-598ff6e2, REQ-FUNC-d163940e, REQ-REL-0b6741e8, REQ-DATA-78cc13a4, REQ-DATA-80c9fd5f, REQ-FUNC-055e0e83, REQ-FUNC-b56759ed, REQ-FUNC-0df4f7c1, REQ-PLAT-0ad9a136, REQ-PLAT-5effdc63); none linked, tests/ is C-only.
- 2026-12-02 components: Finding libsigrok-bindings-cxx (suspected defects, not fixed): Analog::scale() and offset() return a shared_ptr to a Rational owned by a local unique_ptr that is deleted on return (bindings/cxx/classes.cpp:1291-1311), a dangling pointer; Output never checks sr_output_new for NULL (classes.cpp:1640-1658); check() throws from ~Context, ~Session and ~Output (classes.cpp:221 and others), so an error there terminates the process; noexcept datafeed and stopped trampolines do not catch user exceptions; map_to_hash_variant hash tables and packets built by create_*_packet are never freed (classes.cpp:51-60, 292-384, 1448, 1645, 1655); ConfigKey::parse_string lets std::out_of_range escape (ConfigKey_methods.cpp:135-161); enums.timestamp does not depend on the *_methods.hpp/.i files (Makefile.am:940-941). Migration inventory: configure prefers glibmm-2.4 when both are installed and does not tie glibmm-2.68 to C++17 (configure.ac:438-470); public Glib types are VariantBase, VariantContainerBase and DateTime (no ustring, RefPtr or sigc in libsigrokcxx); DateTime uses to_unix, get_microsecond, create_now_utc(gint64) and add_seconds (classes.cpp:294-295,1159-1160); Variant constructors at classes.cpp:554,593,1184,1539,1547 and ConfigKey_methods.cpp:167 must keep their reference semantics under 2.68; the auto_ptr warning suppression at libsigrokcxx.hpp:75-79 targets old glibmm-2.4; PulseView selects glibmm on its own and uses sigc::mem_fun with a pointer at pv/session.cpp:1250, a form sigc++-3 dropped (pulseview adoption).
- 2026-12-02 components: Adopted libsigrok-bindings-swig: .agentic/knowledge/libsigrok-bindings-swig.md; 8 active requirements (REQ-FUNC-e1fdcbbb, REQ-REL-0b631d2b, REQ-DATA-15c74a32, REQ-DATA-1e46d59e, REQ-REL-22be3dc8, REQ-DATA-dc25b8f0, REQ-FUNC-1f3be4a9, REQ-FUNC-3bf6e89b); none linked. Binding gating is REQ-PLAT-a10f7823 under build-packaging. No project build ships these bindings (staging copies only libraries, binaries and decoders; MXE has no SWIG); whether Linux builders compile them is UNKNOWN until a configure summary is checked (pygobject-3.0.pc likely absent).
- 2026-12-02 components: Finding libsigrok-bindings-swig (suspected defects, not fixed): Python InputFormat.create_input always raises AttributeError because the pythoncode calls self._create_input while the extension is _create_input_kwargs (bindings/python/sigrok/core/classes.i:516,526); option kwargs compare GVariantType pointers from a temporary VariantType with G_VARIANT_TYPE_* literals, so non-empty kwargs to create_input/create_output raise ValueError (classes.i:367-382, inferred); an unknown option name inserts a null shared_ptr and dereferences it (Python :403/:367, Ruby classes.i:282/248); UINT64 values go through signed PyLong_AsLong without error checks (:327-372, inferred); Logic/Analog ndarrays wrap the payload without a base object, so they can outlive the packet (:570,:589, inferred); the buffer from PyObject_GetBuffer is never released (:603-605); Ruby callback VALUE allocations leak and sigrok::Error is thrown across rb_hash_foreach (ruby/classes.i:135-168,282-306); a Java map out-typemap would not compile if used (java classes.i:178-200). Migration: setup.py imports distutils (removed from the stdlib in Python 3.12) and is driven via setup.py build_ext/install (Makefile.am:1002-1009); PyInt_* macros rely on SWIG compatibility; Ruby ANYARGS casts; Glib::DateTime has no typemap.
- 2026-12-02 components: Adopted libsigrok-build-packaging: .agentic/knowledge/libsigrok-build-packaging.md; 10 active requirements (REQ-PLAT-68a551cc, REQ-PLAT-da673432, REQ-REL-eedb0e27, REQ-FUNC-62f72dcc, REQ-PLAT-a10f7823, REQ-REL-50615f6b, REQ-PLAT-4b2d837c, REQ-FUNC-e3692e37, REQ-PLAT-cd0589f5, REQ-PLAT-e6adfb7d); REQ-FUNC-e3692e37 linked to tests/version.c. Proposed requirements for glibmm order and project driver registration were not duplicated: they are REQ-PLAT-0ad9a136, REQ-PLAT-af988abb and REQ-PLAT-b9d74ed5.
- 2026-12-02 components: Finding libsigrok-build-packaging (suspected defects, not fixed): make dist likely fails because configure.ac:32 enables check-news while NEWS:1 is 0.5.0 and the package is 0.6.0 (inferred, not run); HACKING:67 still says to add a driver_info entry in src/drivers.c, whereas drivers self-register via SR_REGISTER_DEV_DRIVER into a linker section; README requirement versions drift from configure (gio, Python >= 3.8, SWIG); libsigrok.pc.in:9 requires glib-2.0 without the 2.32 minimum; Doxyfile_internal has no consumer and the C++ Doxygen run discards stderr. Neither first-party device (04b5:3062, 1a86:ffcc) is in contrib/60-libsigrok.rules, and the thin Linux tarball's own udev rule covers only the DSO-3062L (02_Tools/build/build_linux.sh:235-237), so the DL16 needs root there (linux-build-tooling scope). Migration: with both glibmm series installed configure picks 2.4 regardless of PulseView; C++17 is optional, so a C++14 compiler passes configure and fails later on glibmm-2.68 headers (inferred); obsolete autoconf forms (two-argument AC_CHECK_TYPE, AC_C_CONST) and automake -Werror; AX_PROG_JAVAC/AX_PYTHON_MODULE need autoconf-archive. Upstream-stale metadata: sigrok.org/sourceforge URLs, NEWS ends at 0.5.0, Doxyfile 'unreleased snapshot'.
- 2026-12-02 components: Adopted libsigrok-driver-hantek-dso3062l: .agentic/knowledge/libsigrok-driver-hantek-dso3062l.md; 15 active requirements (REQ-PLAT-af988abb, REQ-FUNC-89ee1d64, REQ-REL-4406c8a6, REQ-FUNC-7dc7e00c, REQ-DATA-c80b016d, REQ-REL-496a6fbf, REQ-DATA-13a6df9b, REQ-FUNC-d05167b7, REQ-DATA-3f4722c2, REQ-FUNC-cd9b6208, REQ-REL-7ebab736, REQ-FUNC-a27b129e, REQ-FUNC-8d29b60d, REQ-FUNC-bd1d63df, REQ-REL-dbdc159f); REQ-PLAT-af988abb linked to the three 02_Tools driver-listing scripts; the other 14 use Manual: bench verification based on 04_HardwareDocu/Hantek_DSO3062L and the bench commits (ca1a7d1, 04ad0da, f7b3e5a, 8a680d5, 96c16d7, cf8a6ce, 9512c9f, b3a0fd1, 10ab6cb, 23f8ef0).
- 2026-12-02 components: Finding libsigrok-driver-hantek-dso3062l (suspected defects, not fixed): config_set accepts unlisted rates whose integer divider is non-zero and captures them at a different rate, e.g. 3 MHz runs at 100/33 MHz, contrary to the comment 'Reject rather than silently round' (api.c:525-535 with ticks_for_rate in protocol.c:312-324); limit_samples is documented as capping continuous mode but roll mode never checks it (protocol.h:347-349 vs protocol.c:1448-1550); the software-trigger path returns SR_OK for a short stream where the plain path reports an error (protocol.c:1242-1267 vs 1404-1408); post-trigger length differs by one sample between the 0x0f encoder and the read path for some depths (protocol.c:373 vs 1173,1317, inferred); relay programming sleeps up to about 0.5 s synchronously in acquisition start; relay cache survives close; pattern trigger at 16M holds 64 MB plus conversion buffers. Stale text: protocol.c:752-753 says the order is the vendor's (it deliberately is not), protocol.c:866-873 says analog is raw counts (it is volts), protocol.h:94 and protocol.c:995 cite moved document paths. Unproven per the docs: relay bits 11/12 identity (b56aeca), CH2 calibration (verified on CH1 only, 8a680d5), the trigger HF reject filter, EXT level conversion.
- 2026-12-02 components: Adopted libsigrok-driver-atk-dl16: .agentic/knowledge/libsigrok-driver-atk-dl16.md; 13 active requirements (REQ-PLAT-b9d74ed5, REQ-FUNC-4a87bdfa, REQ-FUNC-c517e6ad, REQ-FUNC-492a5cdf, REQ-FUNC-936096fa, REQ-DATA-f6ea6d41, REQ-FUNC-47828854, REQ-DATA-dc104bf8, REQ-FUNC-179cc7f1, REQ-DATA-3ba8c454, REQ-REL-c9816d3e, REQ-REL-ff7453f7, REQ-FUNC-d3dc4e70); REQ-PLAT-b9d74ed5 linked to the three 02_Tools driver-listing scripts; the other 12 use Manual: bench verification based on 04_HardwareDocu/ATK_DL16/Protocol_Extraction.md sections 16-18 and commits e83d32e, 8eb261a. PWM output has frame-level evidence only (8eb261a: not yet measured on a scope).
- 2026-12-02 components: Finding libsigrok-driver-atk-dl16 (suspected defects, not fixed): a bulk read that times out after partly filling its buffer is discarded (protocol.c:838, 'ret == LIBUSB_ERROR_TIMEOUT || transferred == 0' breaks before using transferred), which may explain the short captures the protocol document attributes to the device; transferred is uninitialized and most USB errors exit the loop before the ret < 0 check, so an unplug mid-capture can poll forever (protocol.c:800,835-845, inferred); disabled channels get trigger nibble 0 and only the length common to all 16 channels is emitted, so a capture with a channel disabled may return nothing (protocol.c:291-299,549-554, unverified - every bench run used all 16); no SR_DF_TRIGGER packet is ever sent, so frontends show no trigger marker; LOGIC_THRESHOLD_CUSTOM is unvalidated and wraps above 12.7 V (api.c:458-460, protocol.c:249-253); PWM duty is rounded to whole percent and config_set stores values before pwm_apply can fail; continuous mode accepts 500 MHz though streaming is reliable only to about 10 MHz per the document. The protocol document contradicts itself on the 0x12 length and the drain/stop order, and its header still says no code was written.
- 2026-12-02 components: Adopted libsigrok-driver-demo: .agentic/knowledge/libsigrok-driver-demo.md; 11 active requirements (REQ-FUNC-8f31cd8e, REQ-FUNC-f6d22366, REQ-DATA-f273b2c4, REQ-DATA-113a9a37, REQ-DATA-940d45bb, REQ-DATA-80ad04bb, REQ-FUNC-98cc2786, REQ-FUNC-325199da, REQ-FUNC-061945ef, REQ-NFR-4c17c2b4, REQ-FUNC-e05b839f); REQ-FUNC-e05b839f linked to tests/driver_all.c::test_driver_init_all. Analog amplitude/offset scaling and counter patterns above eight channels have no requirement because of the defects below.
- 2026-12-02 components: Finding libsigrok-driver-demo (suspected defects, not fixed): with non-default amplitude/offset or the random pattern, scaled samples are written through ag->packet.data, which points at the shared waveform table from scan, so scaling compounds and tables are overwritten (protocol.c:508-525, api.c:201, inferred); the incremental pattern writes logic_data[i + j] with i stepping per byte, overrunning the buffer by unit size - 1 with more than 8 channels (protocol.c:304-309); walking-one/zero walks per byte, not across all channels; limit_frames is decremented in place, so the next run has no frames (protocol.c:719); a trigger permanently disables the analog channels (api.c:518-522); disabled-channel masking goes by count, not position; samplerate and capture ratio are not range-checked; random data uses unseeded rand(). The disabled samplerate test in tests/driver_all.c would not compile.

## Rulings


## State

status: waiting
reported: components - paused
next: Continue with libsigrok-drivers-la-usb-fx2
must_read: .agentic/tasks/TASK-ccc346c1.md, .agentic/steps/adopt.md
changed: Batch 3: knowledge pages libsigrok-bindings-swig, -build-packaging, -driver-hantek-dso3062l, -driver-atk-dl16, -driver-demo; 57 active requirements; 5 components ticked (15/25); 10 Log entries
evidence: python .agentic/aegis.py check --full (exit 0; errors=0; my records show no-linked-tests warnings and manual-verification notes only); claims spot-checked with sed/grep in 05_Software/libsigrok and 02_Tools; no tests run (RULING-006)
issues: 26 first-party requirements verified only by Manual bench methods; DSO-3062L accepts unlisted rates and rounds them; DL16 discards partial bulk reads and sends no trigger packet; demo amplitude path overwrites shared tables; SWIG create_input broken in Python
spec_compliance:
implementation_quality:
review_round:
