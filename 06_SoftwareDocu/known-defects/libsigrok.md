# libsigrok known defects

Status on 2026-12-03, after the pre-freeze fixes (`f8361d3`, `781fdba`):
278 rows, 29 gone, 249 open. An open row is behavior the migration baseline
records as it is; a gone row names the commit that fixed it. SR-059, SR-130
and SR-139 are fixed in code and tested on the fake buses, but still need a
bench check on an instrument.

Source: the 24 "Finding" log lines of `.agentic/tasks/TASK-ccc346c1.md`
(libsigrok AEGIS adoption, 2026-12-02), split into one row per defect and
deduplicated. Paths are relative to `05_Software/libsigrok/` unless they start
with `02_Tools/` or `04_HardwareDocu/`. Checked against the tree at `3e51d67`.

Line numbers: only `src/serial.c`, `src/transform/transform.c`, the two
first-party drivers and `Makefile.am` changed since the findings were written.
The first-party driver files lost their 19-line licence header in `832a03f`,
so their cited lines moved up by 19; the "current" column has the corrected
lines.

Column legend:

- Evidence: the label as recorded (`suspected` where the finding gave none,
  `INFERRED`/`unverified` where it said so), then `re-checked` if the current
  code was opened and shows the defect, or `gone (<commit>)` if that commit
  fixed it.
  A row without `re-checked` was not opened (recorded evidence only).
- Class: `crash` (NULL/UAF/OOB/overflow/double free from internal logic),
  `hang`, `data`, `wire`, `api` (wrong return/contract; also leaks and
  build-system failures, marked so), `security` (device- or file-controlled
  input reaching memory), `cosmetic`.
- Testable here: `yes` = an existing harness reaches it (public API,
  file input/output, `tests/usb_fake.c` sync control/bulk, the fake SCPI
  instance or fake `serial->lib_funcs` in `tests/core_internal.c`, pure
  parser functions); `yes*` = no instrument needed, but the fake has to be
  extended or wired to that driver (fake serial read/write, SCPI fake as
  `sdi->conn`, extra libusb calls, loopback TCP); `no` = needs the instrument
  or an unfaked stack (async libusb transfers, libftdi, hidapi, BlueZ, VISA,
  VXI-11, sysfs GPIO).

| ID | Component | File:line (current) | Defect (one line) | Evidence | Class | Party | Testable here | Size |
|---|---|---|---|---|---|---|---|---|
| SR-001 | core-api | src/hwdriver.c:891-892 | sr_config_set returns from a failed check_key before the unref at 898; the sunk GVariant leaks | suspected; re-checked | api (leak) | upstream | yes | S |
| SR-002 | core-api | src/hwdriver.c:881-883 | sr_config_set ref-sinks `data` before its NULL check (GLib critical on NULL) | suspected; re-checked | api | upstream | yes | S |
| SR-003 | core-api | src/hwdriver.c:752,761 vs 893 | check_key calls g_variant_get_uint64 before sr_variant_type_check; a wrong-typed value gives a critical and a misleading error | suspected; re-checked | api | upstream | yes | S |
| SR-004 | core-api | src/device.c:155-162 | sr_dev_channel_enable does not roll back channel->enabled when the driver refuses, despite its comment | suspected; re-checked | api | upstream | yes | S |
| SR-005 | core-api | src/device.c:866-867,938 | sr_dev_inst_connid_get documents a caller-owned copy but returns the cached pointer | suspected; re-checked | api | upstream | yes | S |
| SR-006 | core-api | src/device.c:186-192 | sr_next_enabled_channel loops forever when no channel is enabled (agilent-dmm hits it with no enabled channel) | suspected; gone (f8361d3) | hang | upstream | yes | S |
| SR-007 | core-api | src/sw_limits.c:163,243 | time limit uses `>` in check but `>=` in get_remain | suspected; re-checked | api | upstream | yes | S |
| SR-008 | core-api | src/std.c:624 | std_gvar_tuple_rational passes the signed numerator to g_variant_new_uint64 | suspected; re-checked | data | upstream | yes | S |
| SR-009 | core-api | src/backend.c:578,644-646 | sr_init leaks the driver list on a late failure | suspected; re-checked | api (leak) | upstream | yes* | S |
| SR-010 | core-api | tests/driver_all.c:49-60 | [test] samplerate test is under `#if 0` and would not compile (undeclared sr_ctx) | suspected; re-checked | api (test) | upstream | yes | S |
| SR-011 | core-api | tests/lib.c:100,119 | [test] samplerate helpers treat driver->context as a GSList | suspected; re-checked | api (test) | upstream | yes | S |
| SR-012 | session-data | src/session.c:1527 (copy_src 1494) | sr_packet_copy(META) passes NULL meta_copy->config as user data; copy_src writes through NULL | suspected; gone (f8361d3) | crash | upstream | yes | S |
| SR-013 | session-data | src/session.c:1537,1542 | sr_packet_copy(LOGIC) allocates and copies length*unitsize although length is bytes; over-read | suspected; gone (f8361d3) | crash | upstream | yes | S |
| SR-014 | session-data | src/session.c:1569-1571,1618-1619 | FRAME_BEGIN/END unhandled in packet copy (error) and free (log only) | suspected; re-checked | api | upstream | yes | S |
| SR-015 | session-data | src/strutil.c:1213-1215,1244 | sr_parse_sizestring skips the character after a fraction: "1.5k" parses as 1 | INFERRED; gone (f8361d3) | data | upstream | yes | S |
| SR-016 | session-data | src/strutil.c:1334-1379 | sr_parse_period/voltage return SR_OK without setting *q when there is no suffix | suspected; re-checked | api | upstream | yes | S |
| SR-017 | session-data | src/session_file.c:240-393 | sr_session_load returns errors after sr_session_new without destroying the half-built session | suspected; re-checked | api (leak) | upstream | yes | S |
| SR-018 | session-data | src/soft-trigger.c:147,157 | soft trigger counts edge-match evaluations, not samples | suspected; re-checked | data | upstream | yes | M |
| SR-019 | session-data | src/soft-trigger.c:231-233 | rewind clamps to i=-1, so the next sample starts at unitsize-1 (misaligned for unitsize>1) | suspected; re-checked | data | upstream | yes | S |
| SR-020 | session-data | src/conversion.c:55-56,93-94 | sr_a2l_* treat float data as native float, ignoring unitsize, byte order, scale and offset | suspected; re-checked | data | upstream | yes | M |
| SR-021 | session-data | src/transform/transform.c:272-285 vs src/session.c:1154 | sr_transform_free does not unlink the instance from session->transforms; sr_session_send uses freed memory | suspected; gone (f8361d3) | crash | upstream | yes | S |
| SR-022 | input-core | tests/input_binary.c:215-223 | [test] data checks never run: dev_inst fetched before any data (NULL), session_dev_add(NULL) unchecked, no sr_input_end | suspected; re-checked | api (test) | upstream | yes | S |
| SR-023 | input-core | src/input/raw_analog.c:265-268 vs 247 | cleanup unrefs the static option defaults without resetting them; next instance uses freed variants | suspected; gone (f8361d3) | crash | upstream | yes | S |
| SR-024 | input-core | src/input/wav.c:265-277 | data chunk not found in a small buffer: continues with offset -1 | suspected; re-checked | security | upstream | yes | S |
| SR-025 | input-core | src/input/csv.c:279-280,986 | a timestamp-derived rate wins over the user samplerate | suspected; re-checked | data | upstream | yes | S |
| SR-026 | input-core | src/input/csv.c:79-81 vs 1837 | file comment says header is off by default; the default is TRUE | suspected; re-checked | cosmetic | upstream | yes | S |
| SR-027 | input-core | src/input/csv.c:1514 | initial_receive copies len = p - str - 1, dropping one character | suspected; re-checked | data | upstream | yes | S |
| SR-028 | input-core | src/input/vcd.c:1216 | get_int_val shifts a promoted int by up to 56 bits (UB; wrong values above 32 bits) | suspected; re-checked | data | upstream | yes | S |
| SR-029 | input-core | src/input/input.c:433-434,540-541 | sr_input_scan_buffer/file do not check sr_input_new for NULL | suspected; re-checked | crash | upstream | yes | S |
| SR-030 | input-formats | src/input/logicport.c:965-967 | without AcquiredChannelList, `&= ~all_mask` keeps only bits above the channel count: no wire enabled | suspected; re-checked | data | upstream | yes | S |
| SR-031 | input-formats | src/input/logicport.c:1127 | cleanup frees channels owned by the sdi (double free) | suspected; re-checked | crash | upstream | yes | S |
| SR-032 | input-formats | src/input/saleae.c:805 | Logic 1 analog compares the channel index with samples_per_channel | suspected; re-checked | data | upstream | yes | S |
| SR-033 | input-formats | src/input/saleae.c:832-836,650 | Logic 2 analog computes count from down_sample but adds 1 sample | suspected; re-checked | data | upstream | yes | S |
| SR-034 | input-formats | src/input/saleae.c:1185-1187 vs 524-527 | wordsize option offers 64 while parse_header rejects more than 32 bits | suspected; re-checked | api | upstream | yes | S |
| SR-035 | input-formats | src/input/isf.c:486-494 | adds 10 to confidence for a .isf name, but lower confidence wins | suspected; re-checked | api | upstream | yes | S |
| SR-036 | input-formats | src/input/isf.c:568-586 | LSB loop starts at data[bytnr] (one past, wrong value); signed char sign-extends bytes | suspected; re-checked | security | upstream | yes | S |
| SR-037 | input-formats | src/input/isf.c:374,703-704 | BYT_NR 0 accepted; division by zero | suspected; re-checked | security | upstream | yes | S |
| SR-038 | input-formats | src/input/protocoldata.c:1754-1758 | SPI miso-then-mosi never sets taken; one byte lands in both MISO and MOSI | suspected; re-checked | data | upstream | yes | S |
| SR-039 | input-formats | src/input/protocoldata.c:2734,2752 | frees g_strdup memory with free() | suspected; re-checked | crash | upstream | yes | S |
| SR-040 | input-formats | src/input/protocoldata.c:3503,3632 | cleanup() exists but is not registered as `.cleanup`; leaks | suspected; re-checked | api (leak) | upstream | yes | S |
| SR-041 | input-formats | src/input/trace32_ad.c:731 | reads buf->str[len-1] on an empty buffer | suspected; re-checked | security | upstream | yes | S |
| SR-042 | input-formats | src/input/trace32_ad.c:683-714 | indexes channels[pod][ch] with unchecked file values | suspected; re-checked | security | upstream | yes | S |
| SR-043 | input-formats | src/input/trace32_ad.c:910 | no `.cleanup` callback; leaks | suspected; re-checked | api (leak) | upstream | yes | S |
| SR-044 | input-formats | src/input/stf.c:315-317,518 | 1U << input_id with an unchecked id from the file | suspected; re-checked | security | upstream | yes | S |
| SR-045 | input-formats | src/input/stf.c:560,592,617 | more than 16 traces: unit_size 3 overruns the 2-byte unit_buffer | suspected; re-checked | security | upstream | yes | S |
| SR-046 | output-transform | src/transform/scale.c:95-100 | default factor built as g_variant_new("(xt)", &p, &q): pointers become the factor | suspected; re-checked | data | upstream | yes | S |
| SR-047 | output-transform | src/output/wav.c:355 | cleanup unrefs the static scale default without resetting it; UAF on a second WAV export | suspected; gone (f8361d3) | crash | upstream | yes | S |
| SR-048 | output-transform | src/output/csv.c:686-687 | pkt_snums = length / length (always 1; zero-length packet divides by zero) | suspected; re-checked | data | upstream | yes | S |
| SR-049 | output-transform | src/output/csv.c:438-440 | header code frees the wrong label strings | suspected; re-checked | crash | upstream | yes | S |
| SR-050 | output-transform | src/transform/transform.c:254-262 | sr_transform_new appended NULL to session->transforms on init failure | suspected; gone (eeb6779) | crash | upstream | yes | S |
| SR-051 | output-transform | src/output/vcd.c:328 | get_timescale_freq divides by a zero samplerate | suspected; gone (f8361d3) | crash | upstream | yes | S |
| SR-052 | output-transform | src/output/bits.c:158 | `i <= length - unitsize` in unsigned arithmetic wraps on a short packet | suspected; gone (f8361d3) | crash | upstream | yes | S |
| SR-053 | output-transform | src/output/hex.c:163 | same unsigned wrap on a short packet | suspected; gone (f8361d3) | crash | upstream | yes | S |
| SR-054 | output-transform | src/output/ols.c:121 | same unsigned wrap on a short packet | suspected; gone (f8361d3) | crash | upstream | yes | S |
| SR-055 | output-transform | src/transform/invert.c:43 | same unsigned wrap; invert writes out of bounds | suspected; gone (f8361d3) | crash | upstream | yes | S |
| SR-056 | output-transform | src/output/wavedrom.c:188 | cleanup `while (--channel_count)` never frees index 0 and wraps when count is 0 | suspected; re-checked | crash | upstream | yes | S |
| SR-057 | output-transform | src/output/wavedrom.c:41-65 | trailing comma (invalid JSON) when the last channel is skipped | suspected; re-checked | data | upstream | yes | S |
| SR-058 | output-transform | src/output/srzip.c:286,376 | reopens and rewrites the archive on every 4 MiB flush (O(n^2) I/O) | INFERRED | hang | upstream | yes | L |
| SR-059 | transport-comm | src/serial.c:651-656 vs src/serial_libsp.c:253-257 | parity swapped on libserialport ports: '8e1' programs odd, '7o1' even (CP2110 correct); every 7o1/7e1 serial-dmm affected | suspected (confirm on hardware); gone (f8361d3; bench check pending) | wire | upstream | yes | S |
| SR-060 | transport-comm | src/serial.c:671-698 | rts/dtr/flow option without '=' dereferenced NULL | suspected; gone (eeb6779) | crash | upstream | yes | S |
| SR-061 | transport-comm | src/serial_tcpraw.c:276-310, src/tcp.c:359-362 | blocking read ignores the timeout; peer close (recv 0) loops forever | suspected; re-checked | hang | upstream | yes* | M |
| SR-062 | transport-comm | src/serial_tcpraw.c:166-196 | tcp_dev is never freed on close | suspected; re-checked | api (leak) | upstream | yes* | S |
| SR-063 | transport-comm | src/serial_hid.c:281-284,977,1029 | auto-search and sn= lookups re-wrap full hid/<chip>/<path> names as raw paths; cannot open | INFERRED | api | upstream | no | M |
| SR-064 | transport-comm | src/bt/bt_bluez.c:636-640 | hci_inquiry failure makes rsp_count (size_t)-1; reads past info | suspected; re-checked | crash | upstream | no | S |
| SR-065 | transport-comm | src/ezusb.c:117-139 | ezusb_upload_firmware leaks the libusb handle on every error path | suspected; re-checked | api (leak) | upstream | yes* | S |
| SR-066 | transport-comm | src/usb.c:415 | libusb_get_device_list failure ignored; devlist used uninitialised | suspected; re-checked | crash | upstream | yes* | S |
| SR-067 | transport-comm | src/modbus/modbus_serial_rtu.c:101,146-150 | CRC written and compared in host byte order (wrong only on big-endian hosts) | suspected; re-checked | wire | upstream | yes* | S |
| SR-068 | transport-comm | src/tcp.c:109 | FD_ISSET(fd, rfds) misses '&' (select-only builds) | suspected; re-checked | api (build) | upstream | yes | S |
| SR-069 | transport-comm | src/serial_hid.c:499, src/serial_bt.c:873 | HID and BT sources both register fd -1 as the source key | suspected; re-checked | api | upstream | no | M |
| SR-070 | transport-comm | src/usb.c:36-38,264-268 | Windows build relies on a patched libusb (stock get_pollfds returns NULL; libusb_os_handle not stock) | INFERRED | api (build) | upstream | no | M |
| SR-071 | transport-comm | src/serial_hid.c:111-141 | get_hidapi_path_copy rejects hidapi >= 0.10 macOS DevSrvsID and newer libusb-backend paths | INFERRED; re-checked | api | upstream | no | M |
| SR-072 | transport-scpi | src/scpi/scpi.c:1314-1325 | sr_scpi_cmd returns with scpi_mutex locked when the channel-select send fails; next call deadlocks | suspected; gone (f8361d3) | hang | upstream | yes | S |
| SR-073 | transport-scpi | src/scpi/scpi.c:1359-1370 | sr_scpi_cmd_resp: same locked-mutex return | suspected; gone (f8361d3) | hang | upstream | yes | S |
| SR-074 | transport-scpi | src/scpi/scpi_visa.c:160-163 vs scpi.c:606-607 | scpi_visa_free g_frees priv, which sr_scpi_free frees again | suspected; re-checked | crash | upstream | no | S |
| SR-075 | transport-scpi | src/scpi/scpi.c:1081-1084 | sr_scpi_get_block returns SR_OK with NULL data for a zero-length block | suspected; gone (f8361d3) | crash | upstream | yes | S |
| SR-076 | transport-scpi | src/scpi/scpi.c:1104-1106 | sr_scpi_get_block returns SR_OK with partial data on a data-phase timeout | suspected; re-checked | data | upstream | yes | S |
| SR-077 | transport-scpi | src/scpi/scpi.c:1078-1093 | block length parsed with sr_atol accepts a sign; '#2-1' passes a negative length to g_string_set_size | suspected; gone (f8361d3) | security | upstream | yes | S |
| SR-078 | transport-scpi | src/scpi/scpi_vxi.c:59,82 | VXI ignores the instrument name from conn and always links inst0 | suspected; re-checked | wire | upstream | no | S |
| SR-079 | transport-scpi | src/scpi/scpi_vxi.c:84-88 | Create_LinkResp.error never checked | suspected; re-checked | api | upstream | no | S |
| SR-080 | transport-scpi | src/scpi/scpi_vxi.c:145-162 | writes above max_send_size are truncated while SR_OK is returned | suspected; re-checked | wire | upstream | no | S |
| SR-081 | transport-scpi | src/scpi/scpi_usbtmc_libusb.c:306-413 | open not undone on error paths; a later open returns SR_OK without claiming the interface | suspected; re-checked | api | upstream | yes* | M |
| SR-082 | transport-scpi | src/scpi/scpi_usbtmc_libusb.c:464-472,566,642-644 | device-supplied TransferSize is signed and can go negative into memcpy | suspected; re-checked | security | upstream | yes* | S |
| SR-083 | transport-scpi | src/scpi/scpi_visa.c:140-143 | read_complete returns SR_ERR (non-zero), which the caller treats as complete | suspected; re-checked | api | upstream | no | S |
| SR-084 | transport-scpi | src/scpi/scpi.c:161 | sr_scpi_send reads buf[-1] for an empty command | suspected; re-checked | crash | upstream | yes | S |
| SR-085 | transport-scpi | Makefile.am:136-139; src/scpi/vxi*.c | vxi.x not in Makefile.am or EXTRA_DIST; generated vxi.h/vxi_clnt.c/vxi_xdr.c carry hand edits a rpcgen rerun drops | suspected | api (build) | upstream | yes | S |
| SR-086 | transport-scpi | configure.ac | VXI needs libtirpc now that glibc lacks Sun RPC; VISA detection only finds librevisa | suspected | api (build) | upstream | no | M |
| SR-087 | meter-parsers | src/dmm/bm85x.c:332-334 | text_len = l - 4 has no lower bound; memcpy into text_buf[15] overflows the stack for a payload under 4 bytes | suspected; gone (f8361d3) | security | upstream | yes | S |
| SR-088 | meter-parsers | src/dmm/es519xx.c:178-183 | VBAR path indexes a 2-element literal with the range index (0-7) | suspected; gone (f8361d3) | security | upstream | yes | S |
| SR-089 | meter-parsers | src/hardware/uni-t-dmm/protocol.c:238-240 | data-byte count from the low nibble (up to 15) of an 8-byte chunk | suspected; re-checked | security | upstream | yes* | S |
| SR-090 | meter-parsers | src/hardware/uni-t-dmm/protocol.c:87-95 | sends samples with mq 0 and for all channels, enabled or not | suspected; re-checked | data | upstream | yes* | S |
| SR-091 | meter-parsers | src/hardware/uni-t-dmm/api.c:166,170 | config_get NULL while GET is advertised; dev_close is a TODO dummy | suspected; re-checked | api | upstream | yes | S |
| SR-092 | meter-parsers | src/dmm/m2110.c:47 | numeric packets cannot validate: sr_atof_ascii needs the whole unterminated buffer | INFERRED; re-checked | data | upstream | yes | S |
| SR-093 | meter-parsers | src/dmm/ms2115b.c:331-334 | returns INFINITY before mq is set, so serial-dmm drops overloads | INFERRED; re-checked | data | upstream | yes | S |
| SR-094 | meter-parsers | src/dmm/mm38xr.c:357-360 | same: overload returned before mq is set | INFERRED; re-checked | data | upstream | yes | S |
| SR-095 | meter-parsers | src/hardware/kern-scale/protocol.c:90-92 | always consumes 15 bytes, misaligning 14-byte streams | INFERRED | data | upstream | yes* | S |
| SR-096 | meter-parsers | src/hardware/serial-lcr/api.c:166 | every channel created with index 0 | suspected; re-checked | data | upstream | yes* | S |
| SR-097 | meter-parsers | src/hardware/serial-dmm/api.c:129-167 | scan writes hooks and state into the shared static model descriptor; bm52x state never freed | suspected; re-checked | api | upstream | yes* | M |
| SR-098 | meter-parsers | src/hardware/serial-dmm/api.c:79-118 | scan error paths return without closing/freeing the port | suspected; re-checked | api (leak) | upstream | yes* | S |
| SR-099 | meter-parsers | src/dmm/vc870.c:385-402 | packet validation is CR/LF only (flags_valid is a TODO) | suspected; re-checked | data | upstream | yes | S |
| SR-100 | meter-parsers | src/hardware/serial-dmm/api.c:200,225 | accepts LIMIT_FRAMES but only counts samples | suspected | api | upstream | yes* | S |
| SR-101 | bindings-cxx | bindings/cxx/classes.cpp:1291-1311 | Analog::scale()/offset() call share_owned_by on a unique_ptr-owned Rational (bad_weak_ptr, else dangling) | suspected; re-checked | crash | upstream | yes | S |
| SR-102 | bindings-cxx | bindings/cxx/classes.cpp:1642-1660 | Output never checks sr_output_new for NULL | suspected; re-checked | crash | upstream | yes | S |
| SR-103 | bindings-cxx | bindings/cxx/classes.cpp:221 and others | check() throws from ~Context, ~Session, ~Output; an error terminates the process | suspected; re-checked | crash | upstream | yes | M |
| SR-104 | bindings-cxx | bindings/cxx/classes.cpp (trampolines) | noexcept datafeed/stopped trampolines do not catch user exceptions | suspected | crash | upstream | yes | S |
| SR-105 | bindings-cxx | bindings/cxx/classes.cpp:51-60,292-384,1448,1645,1655 | map_to_hash_variant tables and create_*_packet packets never freed | suspected | api (leak) | upstream | yes | M |
| SR-106 | bindings-cxx | bindings/cxx/ConfigKey_methods.cpp:135-161 | parse_string lets std::out_of_range escape | suspected; re-checked | api | upstream | yes | S |
| SR-107 | bindings-cxx | Makefile.am:966-967 | enums.timestamp does not depend on the *_methods.hpp/.i files | suspected; re-checked | api (build) | upstream | yes | S |
| SR-108 | bindings-cxx, build | configure.ac:438-470 | prefers glibmm-2.4 when both are installed; glibmm-2.68 not tied to C++17, so C++14 passes configure and fails later | suspected / INFERRED | api (build) | upstream | yes | S |
| SR-109 | bindings-swig | bindings/python/sigrok/core/classes.i:516,526 | InputFormat.create_input calls self._create_input; the extension is _create_input_kwargs (always AttributeError) | suspected; re-checked | api | upstream | yes | S |
| SR-110 | bindings-swig | bindings/python/sigrok/core/classes.i:367-382 | compares GVariantType pointers of a temporary with G_VARIANT_TYPE_* literals; non-empty kwargs raise ValueError | INFERRED; re-checked | api | upstream | yes | S |
| SR-111 | bindings-swig | bindings/python/.../classes.i:403; bindings/ruby/classes.i:282 | unknown option name inserts a null shared_ptr and dereferences it | suspected; re-checked | crash | upstream | yes | S |
| SR-112 | bindings-swig | bindings/python/.../classes.i:327-372 | UINT64 values via signed PyLong_AsLong without error checks | INFERRED; re-checked | data | upstream | yes | S |
| SR-113 | bindings-swig | bindings/python/.../classes.i:570,589 | Logic/Analog ndarrays wrap the payload with no base object; can outlive the packet | INFERRED; re-checked | crash | upstream | yes | S |
| SR-114 | bindings-swig | bindings/python/.../classes.i:603-605 | PyObject_GetBuffer result never released | suspected; re-checked | api (leak) | upstream | yes | S |
| SR-115 | bindings-swig | bindings/ruby/classes.i:135-168,282-306 | callback VALUE allocations leak; sigrok::Error thrown across rb_hash_foreach | suspected | crash | upstream | yes | M |
| SR-116 | bindings-swig | bindings/java/.../classes.i:178-200 | map out-typemap would not compile if used | suspected | api (build) | upstream | yes | S |
| SR-117 | bindings-swig | bindings/python/setup.py:21-22; Makefile.am:1008-1034 | setup.py imports distutils (removed in Python 3.12), driven via setup.py build_ext/install | suspected; re-checked | api (build) | upstream | yes | M |
| SR-118 | bindings-swig | bindings/*/classes.i | PyInt_* rely on SWIG compat macros; Ruby ANYARGS casts; no Glib::DateTime typemap | suspected | api (build) | upstream | yes | M |
| SR-119 | build-packaging | configure.ac:32; NEWS:1 | check-news is on while NEWS starts at 0.5.0 and the package is 0.6.0; make dist likely fails | INFERRED; re-checked | api (build) | upstream | yes | S |
| SR-120 | build-packaging | HACKING:67 | still says to add a driver_info entry in src/drivers.c (drivers self-register) | suspected; re-checked | cosmetic | upstream | yes | S |
| SR-121 | build-packaging | README | requirement versions drift from configure (gio, Python >= 3.8, SWIG) | suspected | cosmetic | upstream | yes | S |
| SR-122 | build-packaging | libsigrok.pc.in:9 | Requires glib-2.0 without the 2.32 minimum | suspected; re-checked | api (build) | upstream | yes | S |
| SR-123 | build-packaging | Doxyfile_internal; Makefile.am | Doxyfile_internal has no consumer; C++ Doxygen run discards stderr | suspected | cosmetic | upstream | yes | S |
| SR-124 | build-packaging | contrib/60-libsigrok.rules; 02_Tools/build/build_linux.sh:227-229 | neither 04b5:3062 nor 1a86:ffcc in the udev rules; the Linux tarball rule covers only the DSO-3062L, so the DL16 needs root | suspected; re-checked | api | first | yes | S |
| SR-125 | build-packaging | configure.ac | obsolete autoconf forms (two-argument AC_CHECK_TYPE, AC_C_CONST) under automake -Werror; AX_PROG_JAVAC/AX_PYTHON_MODULE need autoconf-archive | suspected | api (build) | upstream | yes | S |
| SR-126 | build-packaging | NEWS; Doxyfile; README | stale upstream metadata (sigrok.org/sourceforge URLs, NEWS ends at 0.5.0, "unreleased snapshot") | suspected | cosmetic | upstream | yes | S |
| SR-127 | hantek-dso3062l | src/hardware/hantek-dso3062l/api.c:524-535 | config_set accepted unlisted rates with a non-zero divider and captured them at another rate | suspected; gone (3e51d67) | wire | first | yes | S |
| SR-128 | hantek-dso3062l | protocol.h:328-330 vs protocol.c:1429-1531 | limit_samples documented as capping continuous mode, but roll_read never checks it | suspected; re-checked | api | first | yes | S |
| SR-129 | hantek-dso3062l | protocol.c:1223-1248 vs 1385-1389 | software-trigger path returns SR_OK for a short stream; the plain path reports an error | suspected; re-checked | api | first | yes | S |
| SR-130 | hantek-dso3062l | protocol.c:354 vs 1154,1298 | post-trigger length differs by one sample between the 0x0f encoder and the read path (10240 at 33 %: 6860 vs 6861) | INFERRED; gone (781fdba; bench check pending) | data | first | yes | S |
| SR-131 | hantek-dso3062l | protocol.c:481 | relay programming sleeps up to about 0.5 s synchronously in acquisition start | suspected; re-checked | hang | first | yes | M |
| SR-132 | hantek-dso3062l | protocol.c:755-760; api.c dev_close | relay cache (relay_valid) survives close, so a reopen may skip relay programming | suspected; re-checked | wire | first | yes | S |
| SR-133 | hantek-dso3062l | protocol.c:1177 | pattern trigger at 16M holds 64 MB plus conversion buffers | suspected; re-checked | api | first | yes | M |
| SR-134 | hantek-dso3062l | protocol.c:733-734 | comment says the order is the vendor's (it deliberately is not) | suspected; re-checked | cosmetic | first | yes | S |
| SR-135 | hantek-dso3062l | protocol.c:847-854 | comment says analog is raw counts (it is volts) | suspected; re-checked | cosmetic | first | yes | S |
| SR-136 | hantek-dso3062l | protocol.h:75; protocol.c:976 | cite moved document paths | suspected; re-checked | cosmetic | first | yes | S |
| SR-137 | atk-dl16 | src/hardware/atk-dl16/protocol.c:836-848 | a bulk read that timed out after partly filling its buffer was discarded | suspected; gone (3e51d67) | data | first | yes | S |
| SR-138 | atk-dl16 | protocol.c:796-848 | uninitialised transferred; USB errors left the loop as idle, so an unplug polled forever | INFERRED; gone (3e51d67) | hang | first | yes | S |
| SR-139 | atk-dl16 | protocol.c:285-291,545-552 | disabled channels get trigger nibble 0 and only the length common to all 16 channels is emitted; a capture with a channel disabled may return nothing | unverified; gone (781fdba; bench check pending) | data | first | yes | M |
| SR-140 | atk-dl16 | protocol.c (whole file) | no SR_DF_TRIGGER packet is sent; frontends show no trigger marker | suspected; re-checked | data | first | yes | S |
| SR-141 | atk-dl16 | api.c:463-468 | LOGIC_THRESHOLD_CUSTOM wrapped above 12.7 V | suspected; gone (3e51d67) | wire | first | yes | S |
| SR-142 | atk-dl16 | protocol.c:374-376 | PWM duty rounded to whole percent | suspected; gone (3e51d67) | wire | first | yes | S |
| SR-143 | atk-dl16 | api.c:414,423,428 | config_set stores PWM freq/duty before pwm_apply can fail; state diverges from the device | suspected; re-checked | api | first | yes | S |
| SR-144 | atk-dl16 | api.c:440,480 | continuous mode accepts 500 MHz though streaming is reliable only to about 10 MHz | suspected; re-checked | data | first | yes | S |
| SR-145 | atk-dl16 | 04_HardwareDocu protocol document | contradicts itself on the 0x12 length and drain/stop order; header says no code was written | suspected | cosmetic | first | yes | S |
| SR-146 | demo | src/hardware/demo/protocol.c:508-525; api.c:201 | scaled samples written through packet.data, which points at the shared waveform table; scaling compounds | INFERRED; re-checked | data | upstream | yes | S |
| SR-147 | demo | src/hardware/demo/protocol.c:304-309 | incremental pattern writes logic_data[i + j] with i per byte; overruns by unitsize - 1 above 8 channels | suspected; re-checked | crash | upstream | yes | S |
| SR-148 | demo | src/hardware/demo/protocol.c (walking-one/zero) | walks per byte, not across all channels | suspected | data | upstream | yes | S |
| SR-149 | demo | src/hardware/demo/protocol.c:719 | limit_frames decremented in place; the next run has no frame limit | suspected; re-checked | api | upstream | yes | S |
| SR-150 | demo | src/hardware/demo/api.c:518-522 | a trigger permanently disables the analog channels | suspected; re-checked | api | upstream | yes | S |
| SR-151 | demo | src/hardware/demo/protocol.c | disabled-channel masking goes by count, not position | suspected | data | upstream | yes | S |
| SR-152 | demo | src/hardware/demo/api.c | samplerate and capture ratio not range-checked | suspected | api | upstream | yes | S |
| SR-153 | demo | src/hardware/demo/protocol.c:302,518,544 | random data uses unseeded rand() | suspected; re-checked | cosmetic | upstream | yes | S |
| SR-154 | la-usb-fx2 | src/hardware/fx2lafw/protocol.c:227-231 | firmware major-version mismatch only logged (break without error); device still opens | suspected; re-checked | api | upstream | yes* | S |
| SR-155 | la-usb-fx2 | src/hardware/saleae-logic-pro/api.c:444-458 | stop never cancels the in-flight transfers yet frees conv_buffer; UAF | suspected; re-checked | crash | upstream | no | M |
| SR-156 | la-usb-fx2 | src/hardware/saleae-logic-pro/protocol.c:894-910 | callback resubmits forever, ignores error/no-device status | suspected; re-checked | hang | upstream | no | M |
| SR-157 | la-usb-fx2 | src/hardware/dreamsourcelab-dslogic/protocol.c:1026,1082 | trigger_receive frees a transfer still referenced by transfers[0] | suspected; re-checked | crash | upstream | no | S |
| SR-158 | la-usb-fx2 | dreamsourcelab-dslogic/protocol.c:1051-1078 | USB source registered and not removed on start errors | suspected; re-checked | api | upstream | no | S |
| SR-159 | la-usb-fx2 | src/hardware/fx2lafw/protocol.c:742-744 | unchecked g_try_malloc buffers | suspected; re-checked | crash | upstream | no | S |
| SR-160 | la-usb-fx2 | src/hardware/fx2lafw/protocol.c:746 | start_transfers failure ignored | suspected; re-checked | api | upstream | no | S |
| SR-161 | la-usb-fx2 | src/hardware/greatfet/protocol.c:961 | shutdown check inverted: post-processing runs while transfers are pending, not after the last | suspected; re-checked | crash | upstream | no | S |
| SR-162 | la-usb-fx2 | src/hardware/greatfet/protocol.c | buffers leak per acquisition | suspected | api (leak) | upstream | no | S |
| SR-163 | la-usb-fx2 | src/hardware/microchip-pickit2/api.c:262-263 | close sets sdi->conn to NULL; a reopen crashes | suspected; re-checked | crash | upstream | yes* | S |
| SR-164 | la-usb-fx2 | src/hardware/microchip-pickit2/protocol.c:148-154 | loops forever on read errors when do_wait | suspected; re-checked | hang | upstream | yes* | S |
| SR-165 | la-usb-fx2 | src/hardware/lecroy-logicstudio/ | ignores transfer status; no data without a trigger | suspected | data | upstream | no | M |
| SR-166 | la-usb-fx2 | dreamsourcelab-dslogic/protocol.c:374-376 | pre-trigger cap computed in uint32 (mem_depth * percent) overflows on 256 Mi models | suspected; re-checked | data | upstream | no | S |
| SR-167 | la-usb-fx2 | five drivers | legacy libusb_handle_events_timeout | suspected | api (build) | upstream | no | M |
| SR-168 | la-usb-vendor | src/hardware/zeroplus-logic-cube/api.c:148 | `for (i = 0; ARRAY_SIZE(...); i++)` constant-true; reads past the table for an unlisted rate | suspected; re-checked | crash | upstream | yes* | S |
| SR-169 | la-usb-vendor | src/hardware/zeroplus-logic-cube/analyzer.c:407-416 | busy-polls with no timeout inside dev_acquisition_start | suspected; re-checked | hang | upstream | yes* | S |
| SR-170 | la-usb-vendor | src/hardware/zeroplus-logic-cube/ | SR_DF_END sent in start and again in stop; configuration in file-scope statics | suspected | api | upstream | yes* | M |
| SR-171 | la-usb-vendor | src/hardware/sysclk-lwla/api.c:500-502 | previous trigger masks stay programmed when no trigger is set | suspected; re-checked | wire | upstream | no | S |
| SR-172 | la-usb-vendor | src/hardware/kingst-la2016/protocol.c:750-758 | a rate at the minimum truncates the 16-bit divider to 0; division by zero | suspected; re-checked | crash | upstream | yes* | S |
| SR-173 | la-usb-vendor | src/hardware/kingst-la2016/protocol.c:909-913 | USB read error treated as capture complete | suspected | data | upstream | yes* | S |
| SR-174 | la-usb-vendor | src/hardware/kingst-la2016/protocol.c:1242-1269 | stop during buffered download can hang | suspected | hang | upstream | no | M |
| SR-175 | la-usb-vendor | src/hardware/hantek-4032l/protocol.c:378-400 | after a submit failure abort cancels uninitialised transfer entries (g_malloc, not g_malloc0) | suspected; re-checked | crash | upstream | no | S |
| SR-176 | la-usb-vendor | src/hardware/hantek-4032l/protocol.c | command transfer leaks per acquisition | suspected | api (leak) | upstream | no | S |
| SR-177 | la-usb-vendor | src/hardware/sysclk-sla5032/ | status polling and full download run synchronously in the main loop (500 s reply timeout); soft trigger leaks | suspected | hang | upstream | no | M |
| SR-178 | la-usb-vendor | src/hardware/ikalogic-scanalogic2/protocol.c:317 | divides by zero when no sample limit is set | INFERRED | crash | upstream | no | S |
| SR-179 | la-ftdi-serial-net | src/hardware/openbench-logic-sniffer/protocol.c:243,277,304,485-488; protocol.h:127 | unitsize from the device-reported probe count, uncapped; memcpy of unitsize bytes from 4-byte sample[] into a limit*4 buffer (heap overflow above 32 probes) | suspected; re-checked | security | upstream | yes* | S |
| SR-180 | la-ftdi-serial-net | src/hardware/openbench-logic-sniffer/api.c:207-212 | unitsize left 0 for devices without metadata | suspected; re-checked | data | upstream | yes* | S |
| SR-181 | la-ftdi-serial-net | src/hardware/pipistrello-ols/protocol.c:276,310 | indexes the 32-entry name table with the reported channel count; overflows sample[4] in demux plus RLE | suspected | security | upstream | no | S |
| SR-182 | la-ftdi-serial-net | src/hardware/ipdbg-la/api.c:51 | reads strs[2] from a conn with fewer than two '/' | suspected; re-checked | crash | upstream | yes | S |
| SR-183 | la-ftdi-serial-net | src/hardware/ipdbg-la/ | trusts device-reported widths for shifts and buffer sizes | suspected | security | upstream | yes* | M |
| SR-184 | la-ftdi-serial-net | src/hardware/ipdbg-la/ | busy-loops on stop | suspected | hang | upstream | yes* | S |
| SR-185 | la-ftdi-serial-net | src/hardware/asix-omega-rtm-cli/api.c:184-196 | runs the executable from OMEGARTMCLI or PATH on every scan | suspected; re-checked | security | upstream | yes | S |
| SR-186 | la-ftdi-serial-net | src/hardware/asix-omega-rtm-cli/ | passes the serial unvalidated after -serial | suspected | security | upstream | yes | S |
| SR-187 | la-ftdi-serial-net | src/hardware/asix-omega-rtm-cli/protocol.c:71,151 | never kills or reaps the child; spins when the child exits | suspected | hang | upstream | yes | M |
| SR-188 | la-ftdi-serial-net | src/hardware/asix-sigma/ | polls READ_MODE without timeout | suspected | hang | upstream | no | S |
| SR-189 | la-ftdi-serial-net | src/hardware/chronovu-la/ | advertises limits it ignores | suspected | api | upstream | no | S |
| SR-190 | la-ftdi-serial-net | openbench-logic-sniffer, pipistrello-ols | stale trigger position reported; fail without a sample limit | suspected | data | upstream | yes* | S |
| SR-191 | la-ftdi-serial-net | src/hardware/ftdi-la/api.c:349-353 | ftdic freed after a failed open but not cleared; later double free | suspected; re-checked | crash | upstream | no | S |
| SR-192 | scope-scpi | src/hardware/hameg-hmo/protocol.c:1616 | sample limit 0 makes `num_samples >= samples_limit` true: stops after one frame | suspected; re-checked | api | upstream | yes* | S |
| SR-193 | scope-scpi | src/hardware/hameg-hmo/protocol.c:1513-1521; lecroy-xstream | dereferences the NULL data that SR-075 returns for a zero-length block | suspected; gone (f8361d3) | crash | upstream | yes* | S |
| SR-194 | scope-scpi | src/hardware/lecroy-xstream/protocol.c:580 | strcmp test inverted: voltage waveforms labelled current | suspected; re-checked | data | upstream | yes* | S |
| SR-195 | scope-scpi | src/hardware/lecroy-xstream/api.c:236,246 | commands formatted with locale-dependent %E | suspected; re-checked | wire | upstream | yes* | S |
| SR-196 | scope-scpi | src/hardware/siglent-sds/protocol.c:803-808 | us/ns trigger-position units swapped | suspected; re-checked | data | upstream | yes* | S |
| SR-197 | scope-scpi | src/hardware/siglent-sds/protocol.c | Kpts multiplied by 10000 | suspected | data | upstream | yes* | S |
| SR-198 | scope-scpi | src/hardware/siglent-sds/protocol.c | buffer pointer advanced by the header size every frame, permanently | suspected | crash | upstream | yes* | S |
| SR-199 | scope-scpi | src/hardware/siglent-sds/protocol.c:802 | reads tokens[4] after checking only for 4 tokens | suspected; re-checked | security | upstream | yes* | S |
| SR-200 | scope-scpi | src/hardware/yokogawa-dlm/protocol.c:1074 (static 1015) | g_array_free on the static data array without resetting it; UAF | suspected; re-checked | crash | upstream | yes* | S |
| SR-201 | scope-scpi | src/hardware/yokogawa-dlm/protocol.c | never sends a header packet | suspected | api | upstream | yes* | S |
| SR-202 | scope-scpi | src/hardware/gwinstek-gds-800/protocol.c:179-241 | device data_size read into a 250 kB buffer up to about 1 MB; up to 500k floats into a 125k stack array | suspected; re-checked | security | upstream | yes* | S |
| SR-203 | scope-scpi | src/hardware/rigol-ds/protocol.c:926-928 | response[len-1] on an empty reply | suspected; re-checked | security | upstream | yes* | S |
| SR-204 | scope-direct | src/hardware/hung-chang-dso-2100/protocol.c:345-356 | num_samples set from num after `while (num--)` (SIZE_MAX) | suspected; re-checked | crash | upstream | no | S |
| SR-205 | scope-direct | src/hardware/link-mso19/protocol.c:371,384 | serial_read_blocking result stored in size_t; a negative error becomes a huge memcpy length | suspected; re-checked | security | upstream | yes* | S |
| SR-206 | scope-direct | src/hardware/link-mso19/ | analog channel gets the index of logic channel 4 | suspected | data | upstream | yes* | S |
| SR-207 | scope-direct | src/hardware/raspberrypi-pico/protocol.c:78-88; api.c:621-644 | writes before buf[0] and one past the receive buffer on read errors | suspected; re-checked | crash | upstream | yes* | S |
| SR-208 | scope-direct | src/hardware/raspberrypi-pico/api.c:358,401,582,620 | uint64 formatted with %lu (LLP64 Windows); values below 4 G print correctly on x64 | suspected; re-checked | cosmetic | upstream | yes* | S |
| SR-209 | scope-direct | src/hardware/hantek-dso/api.c:719-721 | stalls in FETCH_DATA when a transfer times out | suspected; re-checked | hang | upstream | no | S |
| SR-210 | scope-direct | src/hardware/hantek-6xxx/ | streaming stops silently on an empty transfer | suspected | hang | upstream | no | S |
| SR-211 | scope-direct | src/hardware/hantek-6xxx/ | CH2 data labelled CH1 when CH1 is disabled | suspected | data | upstream | no | S |
| SR-212 | scope-direct | src/hardware/hantek-6xxx/ | accepts an unsupported sample rate while programming 100 kHz | suspected | wire | upstream | no | S |
| SR-213 | scpi-instruments | src/hardware/scpi-pps/api.c:810-814 | config_list indexes devc->device->channels, NULL for probed profiles (Chroma 62000P, EA, EEZ, PM2800) | suspected; re-checked | crash | upstream | yes* | S |
| SR-214 | scpi-instruments | src/hardware/scpi-pps/api.c:496-646 | regulation/protection replies decoded although the query failed and *data is unset | suspected | crash | upstream | yes* | S |
| SR-215 | scpi-instruments | src/hardware/scpi-pps/profiles.c:319-353 | response[ret] = 0 runs with ret == SR_OK; EA PS 20xx nominal ratings read as 0 | suspected; re-checked | data | upstream | yes* | S |
| SR-216 | scpi-instruments | src/hardware/scpi-pps/protocol.c:97-98 | one failed query stalls acquisition forever | suspected; re-checked | hang | upstream | yes* | S |
| SR-217 | scpi-instruments | src/hardware/rigol-dg/ | CH2 left disabled after a DG8xx/9xx counter acquisition; MSO5000 acquisition never produces data | suspected | data | upstream | yes* | M |
| SR-218 | scpi-instruments | src/hardware/siglent-sdl10x0/ | OCP threshold read as bool; listed regulation strings cannot be set | suspected | api | upstream | yes* | S |
| SR-219 | scpi-instruments | src/hardware/fluke-45/protocol.c:265 | dereferences a NULL reading after a '!>' or '?>' prompt | suspected; re-checked | crash | upstream | yes* | S |
| SR-220 | scpi-instruments | src/hardware/fluke-45/protocol.c | maps dB to power factor | suspected | data | upstream | yes* | S |
| SR-221 | scpi-instruments | src/hardware/hp-3457a/ | stop never removes the source or sends the end packet | suspected | api | upstream | yes* | S |
| SR-222 | scpi-instruments | src/hardware/hp-3457a/api.c:385 | compares card_id with the REAR_TERMINALS enum | suspected; re-checked | api | upstream | yes* | S |
| SR-223 | scpi-instruments | src/hardware/hp-3478a/api.c:280-281 | DIGITS loop bounded by ARRAY_SIZE(rangeopts) reads past digits_map | suspected; re-checked | crash | upstream | yes* | S |
| SR-224 | scpi-instruments | src/hardware/rohde-schwarz-sme-0x/ | set errors discarded; serial acquisition-stop helper used on a SCPI device | suspected | api | upstream | yes* | S |
| SR-225 | psu-load | src/hardware/maynuo-m97/protocol.c:227; api.c:365-384 | reads holding registers with address -1 ("reply already sent") but never sends a request; likely no samples | suspected; re-checked | data | upstream | yes* | S |
| SR-226 | psu-load | src/hardware/maynuo-m97/api.c | V1 and I1 created with index 0 | suspected | data | upstream | yes* | S |
| SR-227 | psu-load | src/hardware/rdtech-dps/protocol.c:252-263,706-715 | multipliers set only on range paths; earlier reads divide by zero on single-range models | INFERRED; re-checked | data | upstream | yes* | S |
| SR-228 | psu-load | src/hardware/arachnid-labs-re-load-pro/protocol.c:165-168,201-204,238-241 | three getters return with acquisition_mutex locked | suspected; re-checked | hang | upstream | yes* | S |
| SR-229 | psu-load | src/hardware/arachnid-labs-re-load-pro/protocol.c:59 | tests the pointer's bytes (&bufptr) instead of the reply for 'err ' | suspected; re-checked | api | upstream | yes* | S |
| SR-230 | psu-load | src/hardware/manson-hcs-3xxx/protocol.c:72-80 | `bufpos < buflen + 1` then NUL: writes two bytes past the receive buffer | suspected; re-checked | security | upstream | yes* | S |
| SR-231 | psu-load | src/hardware/gwinstek-gpd/protocol.c:62-87 | same two-byte overrun | suspected; re-checked | security | upstream | yes* | S |
| SR-232 | psu-load | src/hardware/manson-hcs-3xxx/protocol.c:73 | reads with no timeout (0) | suspected; re-checked | hang | upstream | yes* | S |
| SR-233 | psu-load | src/hardware/motech-lps-30x/ | compares a real-time timestamp with the monotonic clock (lost replies stall forever); acq_running never cleared | suspected | hang | upstream | yes* | S |
| SR-234 | psu-load | src/hardware/zketech-ebd-usb/protocol.c:207,228 | reads buf[message_length - 1] with message_length 0 | suspected; re-checked | security | upstream | yes* | S |
| SR-235 | psu-load | src/hardware/zketech-ebd-usb/ | every multi-byte command reported as failed | suspected | api | upstream | yes* | S |
| SR-236 | psu-load | src/hardware/atten-pps3xxx/api.c:248 | `(1 << ival) == 0` is always false; channel-mode check dead | suspected; re-checked | api | upstream | yes* | S |
| SR-237 | psu-load | src/hardware/gwinstek-gpd/, gwinstek-psp/ | parse with locale-dependent sscanf %f | suspected | data | upstream | yes* | S |
| SR-238 | psu-load | several psu/load drivers | dev_close clears a mutex that is only initialised at scan | suspected | crash | upstream | yes* | S |
| SR-239 | dmm | src/hardware/fluke-dmm/api.c:55-63,115 | model table has no sentinel; lookup loops until model == 0, reading past the array for an unknown model | suspected; re-checked | security | upstream | yes* | S |
| SR-240 | dmm | src/hardware/fluke-dmm/ (fluke-28x) | 'A' mapped to SR_MQ_VOLTAGE with unit ampere | suspected | data | upstream | yes | S |
| SR-241 | dmm | src/hardware/norma-dmm/protocol.c:73 | xgittoint returns 0-5 for hex digits a-f | suspected; re-checked | data | upstream | yes | S |
| SR-242 | dmm | src/hardware/norma-dmm/protocol.c | flag nibbles combined with <<8 instead of <<4 (modes 0xa/0xb, MAN, LOBATT, continuity misdecoded) | suspected | data | upstream | yes | S |
| SR-243 | dmm | src/hardware/uni-t-ut181a/api.c:412 | passes sdi->conn (serial) to ut181a_waitfor_response, which expects an sdi | suspected; re-checked | crash | upstream | yes* | S |
| SR-244 | dmm | src/hardware/uni-t-ut181a/protocol.c:1720 | buff[sz] = '\0' with sz the buffer size: one byte past | suspected; re-checked | security | upstream | yes | S |
| SR-245 | dmm | src/hardware/uni-t-ut181a/ | always requests recording 1 for follow-up chunks | suspected | wire | upstream | yes* | S |
| SR-246 | dmm | src/hardware/uni-t-ut181a/protocol.c:684 | range auto sends setmode instead of setrange | suspected | wire | upstream | yes* | S |
| SR-247 | dmm | src/hardware/uni-t-ut181a/ | after stop the device cannot be restarted or closed | suspected | api | upstream | no | M |
| SR-248 | dmm | src/hardware/mooshimeter-dmm/protocol.c:798,808 | buffer-mode scale set only for BINARY nodes; never set, buffer samples are 0 | suspected; re-checked | data | upstream | no | S |
| SR-249 | dmm | src/hardware/mooshimeter-dmm/ | writes past tree_id_lookup[0x7F] | suspected | security | upstream | no | S |
| SR-250 | dmm | src/hardware/mooshimeter-dmm/ | close frees channel lists open does not rebuild; no end packet on stop | suspected | crash | upstream | no | M |
| SR-251 | dmm | src/hardware/gmc-mh-1x-2x/ | model forgotten on close; a reopen decodes 2x meters with 1x tables | suspected | data | upstream | yes* | S |
| SR-252 | sensors | src/hardware/testo/protocol.c:70; src/device.c:730 | probe calls sr_dev_open before sdi->driver is set; the device can never be detected | suspected; re-checked | api | upstream | yes* | S |
| SR-253 | sensors | src/hardware/mastech-ms6514/api.c:55,85; src/serial.c:836 | passes a 36-byte buffer with packet size 36; serial_stream_detect needs twice that, so scan always fails | suspected; re-checked | api | upstream | yes* | S |
| SR-254 | sensors | src/hardware/lascar-el-usb/api.c:272,312-313 | 256-byte bulk read into resp[4] on the stack | suspected; re-checked | security | upstream | yes* | S |
| SR-255 | sensors | src/hardware/kecheng-kc-330b/api.c:92-97 | buf[1] up to 30 lets buf[buf[1] + 2] write one past buf[32] | suspected; re-checked | security | upstream | yes* | S |
| SR-256 | sensors | src/hardware/kecheng-kc-330b/ | memory download stalls after the first chunk and sends one value per chunk | suspected | data | upstream | yes* | M |
| SR-257 | sensors | src/hardware/kecheng-kc-330b/ | close reconfigures (clearing the logger) when the config is not dirty | suspected | data | upstream | yes* | S |
| SR-258 | sensors | src/hardware/cem-dt-885x/protocol.c:289-301 | writes buf[buf_len++] before the `> BUF_SIZE` check (one past) | suspected; re-checked | security | upstream | yes* | S |
| SR-259 | sensors | src/hardware/cem-dt-885x/protocol.c:309,330,368 | appends without bound on an unknown record header | suspected; re-checked | security | upstream | yes* | S |
| SR-260 | sensors | src/hardware/colead-slm/protocol.c:60-63; protocol.h:38 | signed char buffer summed against an unsigned checksum; bytes >= 0x80 fail | suspected; re-checked | data | upstream | yes* | S |
| SR-261 | sensors | src/hardware/appa-55ii/ | loops forever in memory mode when the log record count is 0 | suspected | hang | upstream | yes* | S |
| SR-262 | sensors | src/hardware/tondaj-sl-814/ | reads with no timeout | suspected | hang | upstream | yes* | S |
| SR-263 | sensors | src/hardware/mic-985xx/, lascar-el-usb/ | integer division drops decimal resolution | suspected | data | upstream | yes* | S |
| SR-264 | sensors | several sensor drivers | callbacks return FALSE without sending an end packet | suspected | api | upstream | yes* | M |
| SR-265 | energy-relay-misc | src/hardware/teleinfo/api.c:53,79-80 | whole buffer length passed as packet size to serial_stream_detect; scan always fails | suspected; re-checked | api | upstream | yes* | S |
| SR-266 | energy-relay-misc | src/hardware/teleinfo/protocol.c:95,132-134,164 | sscanf %13s into data[13] and strcpy into optarif[5] | suspected; re-checked | security | upstream | yes* | S |
| SR-267 | energy-relay-misc | src/hardware/rdtech-tc/, rdtech-um/ | polling stops for good after one lost or partial response; no resync | suspected | hang | upstream | yes* | M |
| SR-268 | energy-relay-misc | src/hardware/rdtech-tc/; configure.ac | fixed vendor AES-256 key in ECB (format obfuscation); nettle checked without the 3.0 minimum the aes256_* API needs | suspected | api (build) | upstream | yes | S |
| SR-269 | energy-relay-misc | src/hardware/atorch/protocol.c:137,151-153 | negative read result stored in size_t (`len <= 0` misses it); corrupts the buffer index | suspected; re-checked | security | upstream | yes* | S |
| SR-270 | energy-relay-misc | src/hardware/atorch/ | no checksum check | suspected | data | upstream | yes* | S |
| SR-271 | energy-relay-misc | src/hardware/baylibre-acme/gpio.c:67-73 | writes gpioN/direction before export, so export never happens | suspected; re-checked | api | upstream | no | S |
| SR-272 | energy-relay-misc | src/hardware/baylibre-acme/ | GPIO errors read as "power on"; NULL from g_dir_read_name to sscanf; divides by zero at rate 0 | suspected | crash | upstream | no | S |
| SR-273 | energy-relay-misc | src/hardware/bkprecision-1856d/ | locale-dependent strtod; never talks to the device at scan | suspected | data | upstream | yes* | S |
| SR-274 | energy-relay-misc | src/hardware/dcttech-usbrelay/api.c:230,235 | wcslen on buffers left unread when the hid_get_*_string call failed | suspected; re-checked | crash | upstream | no | S |
| SR-275 | energy-relay-misc | src/hardware/dcttech-usbrelay/api.c:154 | 1U << relay_count with a product-string count that can reach 32 or more (UB) | suspected; re-checked | security | upstream | no | S |
| SR-276 | energy-relay-misc | src/hardware/devantech-eth008/ | leaks one of the board's five TCP connections per scan | suspected | api (leak) | upstream | yes* | S |
| SR-277 | energy-relay-misc | src/hardware/juntek-jds6600/ | blocks forever on a silent device | suspected | hang | upstream | yes* | S |
| SR-278 | energy-relay-misc | src/hardware/juntek-jds6600/ | strtof loses frequency precision above about 167 kHz | suspected | data | upstream | yes* | S |

Not rowed (not defects in libsigrok code): the bindings-cxx migration
inventory (public Glib types, DateTime calls, Variant constructors that must
keep reference semantics, the old auto_ptr warning suppression), PulseView's
`sigc::mem_fun` pointer form at `pv/session.cpp:1250` (PulseView adoption),
BlueZ legacy raw-HCI access, and the DSO-3062L items the docs list as
unproven on the bench (relay bits 11/12 identity, CH2 calibration, trigger HF
reject filter, EXT level conversion). Deduplicated: agilent-dmm's
no-enabled-channel loop is SR-006; lecroy-xstream's zero-length block is
SR-193; the glibmm/C++17 configure issue from bindings-cxx and
build-packaging is SR-108.

## Summary

278 rows from 24 findings. 29 are gone: SR-050 and SR-060 (fixed in
`eeb6779`), SR-127, SR-137, SR-138, SR-141 and SR-142 (fixed in `3e51d67`),
the 20 rows of the top 15 below except SR-130 and SR-139 (`f8361d3`), and
SR-130 and SR-139 (`781fdba`). The remaining counts in this paragraph are from
the triage at `3e51d67`, before the pre-freeze fixes.
193 rows were opened in the current code and still show the defect
(`re-checked`). The other 78 carry only the recorded evidence: mostly the
one-clause items with no file:line in the finding.

Counts by Class x Party (gone rows included):

| Class | first | upstream | total |
|---|---|---|---|
| crash | 0 | 55 | 55 |
| hang | 2 | 23 | 25 |
| data | 5 | 56 | 61 |
| wire | 4 | 9 | 13 |
| api | 5 | 74 | 79 |
| security | 0 | 34 | 34 |
| cosmetic | 4 | 7 | 11 |
| total | 20 | 258 | 278 |

`api` includes 13 leaks, 14 build-system rows and 3 test-harness rows.
Open rows: 41 crash, 21 hang, 57 data, 9 wire, 79 api, 31 security,
11 cosmetic. First-party has 13 open rows: 0 crash, 1 hang (SR-131), 2 data,
1 wire (SR-132), 5 api, 4 cosmetic.

Testable here: 136 yes, 97 yes* (fake needs extending or wiring), 45 no.

### Top 15 chosen for fixing before the baseline freeze, all done

1. SR-059 serial parity swapped on libserialport: every 7o1/7e1 serial DMM gets the wrong parity; S, testable through the fake serial lib_funcs (bench check recommended).
2. SR-013 sr_packet_copy(LOGIC) over-reads by a factor of unitsize; crash in a core path; S, public API test.
3. SR-012 sr_packet_copy(META) writes through NULL; crashes on every META copy; S, public API test.
4. SR-021 sr_transform_free leaves the freed transform in session->transforms; UAF in sr_session_send; S, completes the eeb6779 transform fix.
5. SR-072 + SR-073 SCPI commands return with scpi_mutex held after a failed channel select; the next call deadlocks; S, the fake SCPI instance already exists.
6. SR-075 (+ SR-193) zero-length SCPI block returns SR_OK with NULL data, and hameg-hmo/lecroy-xstream dereference it; S, fake SCPI.
7. SR-077 a negative SCPI block length ('#2-1') from the device reaches g_string_set_size; security; S, fake SCPI.
8. SR-047 + SR-023 static option defaults unref'd at cleanup (WAV output, raw_analog input); the second export/import uses freed memory; S, file test.
9. SR-052..SR-055 bits/hex/ols outputs and the invert transform wrap on a packet shorter than unitsize (invert writes OOB); S, one-line guard each, output test.
10. SR-051 VCD export divides by zero when the samplerate is unknown (e.g. data imported without a rate); S, output test.
11. SR-015 sr_parse_sizestring("1.5k") returns 1; wrong sample rates/limits from frontends; S, strutil test already exists.
12. SR-006 sr_next_enabled_channel loops forever with no enabled channel (hangs agilent-dmm and any caller); S, internal test.
13. SR-087 + SR-088 Brymen BM85x stack overflow and ES519xx OOB read from device bytes; security; S, pure parser tests.
14. SR-139 ATK-DL16 emits only the length common to all 16 channels, so a capture with a disabled channel may return nothing; first-party data; M, fake USB bus.
15. SR-130 DSO-3062L post-trigger length is one sample off between encoder and read path; first-party data; S, fake USB bus.

Next tier: the file-input memory-safety group (SR-024, SR-036, SR-037,
SR-041, SR-042, SR-044, SR-045; all `yes`, mostly S), SR-179 (OLS heap
overflow from device metadata), SR-056 (wavedrom cleanup wrap), SR-046
(scale transform default from pointers) and SR-128 (DSO-3062L roll mode
ignores limit_samples).
