# libsigrokdecode known defects

Status on 2026-12-03, after the pre-freeze fixes (`bd31913`, `e0a9ac5`):
196 rows, 39 gone, 157 open. An open row is behavior the migration baseline
records as it is; a gone row names the commit that fixed it.

Source: the 13 `Finding` log lines in `.agentic/tasks/TASK-3356bb22.md`
(2026-12-02), split into one row per defect and re-checked against the
working tree at 3e51d67 on 2026-12-03. Paths are relative to
`05_Software/libsigrokdecode/` (decoders: `<id>/pd.py` under `decoders/`)
unless stated otherwise.

Evidence: the label as recorded (CONFIRMED / PLAUSIBLE / INFERRED; the
engine, python-api, build and IRMP findings carried no label and read as
"suspected"), then `re-checked` when the cited code still shows the defect,
`gone` when a later commit fixed it (commit named), or `not re-checked`
where a quick look could not settle it.

Class: crash / hang / data / api / cosmetic. Party: `first` = ATK-Logic
networking imports (nrzi, 4b5b, ethernet, arp, ipv4, udp) and project-owned
build/packaging; `upstream` otherwise. Size: S a few lines, M, L.

| ID | Decoder/area | File:line (current) | Defect (one line) | Evidence | Class | Party | Size |
|---|---|---|---|---|---|---|---|
| SRD-001 | engine | instance.c:1341,1348 | srd_inst_send_eof sets want_wait_terminate=TRUE before its wait loop, so it never waits for decode() to see EOF and runs flush() concurrently with the worker | suspected, gone (bd31913) | api | upstream | M |
| SRD-002 | engine | instance.c:545,1447,1465; session.c:365 | session destroy frees only di_list; stacked instances were removed from it and srd_inst_free frees only the next_di nodes, so stacked instances and their Python objects leak | suspected, re-checked | api | upstream | M |
| SRD-003 | engine | instance.c:586-607 | srd_inst_find_by_id searches only bottom instances and their direct next_di, not deeper stack levels (doc says it recurses) | suspected, re-checked | api | upstream | S |
| SRD-004 | engine | session.c:128-131; instance.c:1292,1416 | Python exceptions raised by metadata(), flush() and reset() are neither reported nor cleared | suspected, gone (bd31913) | api | upstream | S |
| SRD-005 | engine | instance.c:422-425 | srd_inst_new leaks py_inst when option setting fails (path now also reached with NULL options since eeb6779) | suspected, re-checked | api | upstream | S |
| SRD-006 | engine | session.c:165-188,199 | srd_session_metadata_set takes ownership of the GVariant only on success; error returns leak it | suspected, re-checked | api | upstream | S |
| SRD-007 | python-api | decoder.c:1149-1152; instance.c:1465 | srd_decoder_unload frees every instance of every session via srd_inst_free_all, which does not reset sess->di_list (dangling pointers) | suspected, re-checked | api | upstream | S |
| SRD-008 | python-api | decoder.c:843 | unload leaves the module in sys.modules, so a later srd_decoder_load returns SRD_OK without re-adding the decoder to the list | suspected, re-checked | api | upstream | M |
| SRD-009 | python-api | decoder.c:1061-1065 | loading 'common' leaves its AttributeError pending (srd_exception_catch skipped) | suspected, re-checked | api | upstream | S |
| SRD-010 | python-api | libsigrokdecode.h:158; decoder.c:938 | license documented as gplv2+/gplv3+ but the loader accepts any string | suspected, re-checked | cosmetic | upstream | S |
| SRD-011 | python-api / requirements | decoder.c:1062; log.c | REQ-PLAT-84979f05 rationale says unparsable decoders vanish with no diagnostic, but load errors are logged at SRD_LOG_ERR (shown at default level) | INFERRED, not run | cosmetic | first | S |
| SRD-012 | build | configure.ac:150-154 | explicit --enable-irmp leaves enable_irmp_so empty, disabling libirmp like --disable-irmp | suspected, re-checked | api | upstream | S |
| SRD-013 | build | configure.ac:113 | PYTHON3 probe list stops at python3.8 before plain python3 | suspected, re-checked | cosmetic | upstream | S |
| SRD-014 | ir_irmp | ir_irmp/pd.py:100,119 | reset() never initialises self.samplerate, so decoding without samplerate raises AttributeError instead of SamplerateError (missed by 64ea7ff) | suspected, re-checked | crash | upstream | S |
| SRD-015 | ir_irmp | ir_irmp/pd.py:131 | two ir_irmp instances in one session deadlock: each decode() holds the library mutex until EOF, the second worker blocks, srd_session_send never returns | INFERRED | hang | upstream | M |
| SRD-016 | irmp | irmp/irmp-main-sharedlib.c:187 | irmp_instance_lock(inst, 0) returned trylock's TRUE on success, inverted vs the wait=1 convention | suspected, gone (6e9c159) | api | upstream | S |
| SRD-017 | irmp packaging | 02_Tools/build/build_windows_mxe.sh:70,408; ir_irmp/irmp_library.py:55-58 | Windows build is static-only while the binding loads irmp.dll (Linux: unversioned libirmp.so); no package known to ship a loadable libirmp | INFERRED, not built | api | first | M |
| SRD-018 | ipv4 | ipv4/pd.py:146-147 | DF/MF read from fragment-offset bits 1/2 of byte 6 instead of 0x40/0x20 | CONFIRMED, gone (5196cd4) | data | first | S |
| SRD-019 | udp | udp/pd.py:185 | ascii format: non-UTF-8 byte compared instead of assigned, annotation [None] rejected | CONFIRMED, gone (5196cd4) | crash | first | S |
| SRD-020 | udp | udp/pd.py:154-156,194-198 | payload range ends one byte past the datagram (IndexError without padding/FCS); checksum loop IndexError on odd length | CONFIRMED, gone (5196cd4) | crash | first | S |
| SRD-021 | ethernet / arp / ipv4 | ethernet/pd.py:174; arp/pd.py:104,108 | ethernet passes no EtherType, so arp/ipv4 decode every payload (arp struct.error < 28 bytes, IndexError for oper > 2) | CONFIRMED, gone (5196cd4: arp/ipv4 validate their header; EtherType still not passed) | crash | first | S |
| SRD-022 | arp | arp/pd.py:34,71 | declares outputs [''] and registers OUTPUT_PYTHON but never emits on it | CONFIRMED, re-checked | api | first | S |
| SRD-023 | ethernet | ethernet/pd.py:141-183 | a second frame decoded only if the first ended with T then R (state reset only on R) | CONFIRMED, gone (5196cd4) | data | first | S |
| SRD-024 | lfast | lfast/pd.py:276 | 'rising_edge = ~rising_edge' (bitwise NOT, always truthy) instead of 'not' | CONFIRMED, re-checked | data | upstream | S |
| SRD-025 | lfast | lfast/pd.py:130 | changes the thread-global decimal rounding mode | PLAUSIBLE, re-checked | data | upstream | S |
| SRD-026 | lpc | lpc/pd.py:331-333 | oldlclk updated only on non-rising samples, so every LAD/LFRAME edge while LCLK is high counts as a clock | CONFIRMED, re-checked | data | upstream | S |
| SRD-027 | lpc | lpc/pd.py:212-216 | DMA cycles (addr_nibbles 0) give a negative shift count (ValueError) | CONFIRMED, re-checked | crash | upstream | S |
| SRD-028 | lpc | lpc/pd.py:229 | handle_get_tar resets 'tarcount' while the state uses 'tar_count' | CONFIRMED, re-checked | data | upstream | S |
| SRD-029 | lpc | lpc/pd.py:256-271 | SYNC wait states ignored | CONFIRMED, re-checked | data | upstream | M |
| SRD-030 | parallel | parallel/pd.py:187 | data.to_bytes(1) raises OverflowError for words above 255 on buses wider than 8 bits | CONFIRMED, gone (e0a9ac5) | crash | upstream | S |
| SRD-031 | onewire_link | onewire_link/pd.py:220 | missing comma joins 'Recovery time not long enough' and 'Recovery too short' | CONFIRMED, re-checked | cosmetic | upstream | S |
| SRD-032 | onewire_link | onewire_link/pd.py:335-357 | misses overdrive after an early presence end | PLAUSIBLE, not re-checked | data | upstream | S |
| SRD-033 | spi | spi/pd.py:212-213,265 | cs_was_deasserted is sampled while CS is asserted, so it can never become true | CONFIRMED, gone (e0a9ac5) | data | upstream | S |
| SRD-034 | i2c | i2c/pd.py:211,227,264 | address_format=unshifted put the R/W bit into the ADDRESS payload | CONFIRMED, gone (5196cd4) | data | upstream | S |
| SRD-035 | i2c | i2c/pd.py:300-315 | without samplerate the decoder does not return to idle after STOP | PLAUSIBLE, not re-checked | data | upstream | S |
| SRD-036 | i2c | i2c/pd.py:213-230 | 10-bit read address handling (repeated-start read of a 10-bit slave) | PLAUSIBLE, not re-checked | data | upstream | M |
| SRD-037 | i2cdemux | i2cdemux/pd.py:70-71 | raises 'Invalid stream!' on STOP before any address (capture starting mid-transfer) | CONFIRMED, gone (e0a9ac5) | crash | upstream | S |
| SRD-038 | ssi32 | ssi32/pd.py:106-113 | TypeError when MOSI or MISO is unassigned | CONFIRMED, re-checked | crash | upstream | S |
| SRD-039 | ssi32 | ssi32/pd.py:79-85 | IndexError for SIZE > msgsize-4 | CONFIRMED, re-checked | crash | upstream | S |
| SRD-040 | sipi | sipi/pd.py:165-179 | IndexError on short frames | CONFIRMED, re-checked | crash | upstream | S |
| SRD-041 | uart | uart/pd.py:403-405 | PARITY ERROR payload was the placeholder (0, 1) | CONFIRMED, gone (5196cd4) | data | upstream | S |
| SRD-042 | eeprom24xx | eeprom24xx/pd.py:283 | waits for cmd 'RESTART' but i2c emits 'START REPEAT', so sequential current-address reads are never recognised | CONFIRMED, gone (e0a9ac5) | data | upstream | S |
| SRD-043 | eeprom24xx | eeprom24xx/pd.py:189,351 | byte/page write and random/sequential read chosen by len(bytebuf)==2 regardless of addr_bytes, mislabelling 2-address-byte parts | CONFIRMED, gone (e0a9ac5) | data | upstream | S |
| SRD-044 | eeprom24xx | eeprom24xx/pd.py:166 | address-only write on 2-address-byte parts raises IndexError | CONFIRMED, gone (e0a9ac5) | crash | upstream | S |
| SRD-045 | eeprom24xx | eeprom24xx/lists.py (onsemi_cat24m01) | address-pin labelling for onsemi_cat24m01 | PLAUSIBLE, not re-checked | data | upstream | S |
| SRD-046 | eeprom93xx | eeprom93xx/pd.py:71 | bytes([a]) raises ValueError for addresses above 255 | CONFIRMED, re-checked | crash | upstream | S |
| SRD-047 | eeprom93xx | eeprom93xx/pd.py:128,159 | IndexError on minimal WRITE/WRAL frames (data[2+addresssize] past the end) | CONFIRMED, re-checked | crash | upstream | S |
| SRD-048 | spiflash | spiflash/pd.py:141,535; spiflash/lists.py:56-75 | device_name has no 'atmel' vendor, so RDID/RES/REMS on atmel parts hit KeyError, swallowed by a broad except | CONFIRMED, gone (e0a9ac5) | data | upstream | S |
| SRD-049 | spiflash | spiflash/pd.py:253 | WRSR takes the written status (WEL) from MISO instead of MOSI | CONFIRMED, gone (e0a9ac5) | data | upstream | S |
| SRD-050 | sdcard_spi | sdcard_spi/pd.py:327,331 | R1 Address-error (bit 5) and Parameter-error (bit 6) flags test bit 4 | CONFIRMED, gone (e0a9ac5) | data | upstream | S |
| SRD-051 | sdcard_spi | sdcard_spi/pd.py:167,493 | unknown ACMDs reach getattr('handle_acmd999') and raise AttributeError | CONFIRMED, gone (e0a9ac5) | crash | upstream | S |
| SRD-052 | sdcard_spi | sdcard_spi/pd.py:224,337,367-387 | is_cmd17/is_cmd24, start-token flag and read_buf never cleared, so a second CMD17 never completes | CONFIRMED, gone (e0a9ac5) | data | upstream | S |
| SRD-053 | sdcard_sd | sdcard_sd/pd.py:233 | CMD7 mapped to an R6 response instead of R1b | CONFIRMED, re-checked | data | upstream | S |
| SRD-054 | x2444m | x2444m/pd.py:94 | KeyError for any first byte with bit 7 clear (registers only 0x80-0x87) | CONFIRMED, re-checked | crash | upstream | S |
| SRD-055 | x2444m | x2444m/pd.py | TypeError when MOSI or MISO is unassigned | CONFIRMED, not re-checked | crash | upstream | S |
| SRD-056 | sda2506 | sda2506/pd.py:108 | timeout int(2.5 * (1e6 / samplerate)) is inverted, 0 above 2.5 MHz | CONFIRMED, re-checked | data | upstream | S |
| SRD-057 | atsha204a | atsha204a/pd.py | no length guards; KeyError on unlisted opcodes/status codes | CONFIRMED, not re-checked | crash | upstream | M |
| SRD-058 | atsha204a | atsha204a/pd.py:205 | Lock mode tested without a mask (s[2] instead of s[2] & 0x01) | CONFIRMED, re-checked | data | upstream | S |
| SRD-059 | atsha204a | atsha204a/pd.py:252 | GenKey/GenDig reads s[3] of a 3-byte OtherData field (IndexError) | CONFIRMED, re-checked | crash | upstream | S |
| SRD-060 | ds243x | ds243x/pd.py | DS2432 scratchpad/MAC layouts applied to DS2433 | PLAUSIBLE, not re-checked | data | upstream | M |
| SRD-061 | jtag | jtag/pd.py:180-181,207 | a bit is collected on every EXIT1-* state but only the final one dropped, so EXIT1->PAUSE excursions add spurious bits | CONFIRMED, gone (e0a9ac5) | data | upstream | M |
| SRD-062 | cjtag | cjtag/pd.py:234-235,259 | same EXIT1 spurious-bit defect as jtag | CONFIRMED, gone (e0a9ac5) | data | upstream | M |
| SRD-063 | jtag / jtag_ejtag | jtag/pd.py:177,211; jtag_ejtag/pd.py:373-395 | jtag emits NEW STATE UPDATE-DR before that scan's bitstrings, so jtag_ejtag parses the previous scan's data | CONFIRMED, gone (e0a9ac5) | data | upstream | M |
| SRD-064 | jtag_stm32 | jtag_stm32/pd.py:113,188 | 6-bit JEDEC code extracted with bits[-7:-1] | CONFIRMED, re-checked | data | upstream | S |
| SRD-065 | jtag_stm32 | jtag_stm32/pd.py:214-219 | DAPABORT read from the MSB; 33-vs-31 character compare always warns | CONFIRMED, re-checked | data | upstream | S |
| SRD-066 | jtag_stm32 | jtag_stm32/pd.py:234 | reverses the shared jtag payload list in place | PLAUSIBLE, re-checked | data | upstream | S |
| SRD-067 | cjtag | cjtag/pd.py:317,260 | stores None bits outside OScan1; int('0b0None...') later raises ValueError | CONFIRMED, re-checked | crash | upstream | S |
| SRD-068 | swd | swd/pd.py:211-212 | strict_start=yes raises AttributeError on self.apdp at the first line reset | CONFIRMED, gone (e0a9ac5) | crash | upstream | S |
| SRD-069 | swd | swd/pd.py | reports stale data on WAIT/FAULT acks | PLAUSIBLE, not re-checked | data | upstream | S |
| SRD-070 | swim | swim/pd.py:88,118 | self.samplerate never initialised (AttributeError instead of SamplerateError) | CONFIRMED, gone (64ea7ff) | crash | upstream | S |
| SRD-071 | arm_etmv3 | arm_etmv3/pd.py:113,118 | 5-byte branch masks keep a CPU-state bit as address bit 32 (0xFFFFFFFFE) | CONFIRMED, re-checked | data | upstream | S |
| SRD-072 | arm_itm / arm_etmv3 | arm_itm/pd.py:111; arm_etmv3/pd.py:210 | only CalledProcessError caught, so a missing objdump raises FileNotFoundError from start() | CONFIRMED, re-checked | crash | upstream | S |
| SRD-073 | arm_itm | arm_itm/pd.py:229-230 | IndexError on a 1-byte PC sample packet | CONFIRMED, re-checked | crash | upstream | S |
| SRD-074 | avr_isp | avr_isp/pd.py:92 | KeyError for vendor codes other than 0x1E/0x00 | CONFIRMED, re-checked | crash | upstream | S |
| SRD-075 | avr_isp | avr_isp/pd.py:127 | AttributeError when signature byte 2 arrives first | CONFIRMED, re-checked | crash | upstream | S |
| SRD-076 | avr_isp | avr_isp/pd.py:212 | wrong page-address formula for Write Program Memory Page | CONFIRMED, re-checked | data | upstream | S |
| SRD-077 | avr_pdi | avr_pdi/pd.py:484 | compares int bitval with '0', so the post-BREAK branch never runs | CONFIRMED, re-checked | data | upstream | S |
| SRD-078 | avr_pdi | avr_pdi/pd.py:427 | BREAK with no instruction calls put with a None start sample | CONFIRMED, re-checked | crash | upstream | S |
| SRD-079 | cec | cec/pd.py:23,290 | raised SamplerateError, which the module never defined (NameError) | CONFIRMED, gone (64ea7ff) | crash | upstream | S |
| SRD-080 | spdif | spdif/pd.py | tested self.samplerate that reset() never set (AttributeError) | CONFIRMED, gone (64ea7ff) | crash | upstream | S |
| SRD-081 | edid | edid/pd.py:668 | '1 + cache[offset] & 0x1f' is (1+x)&0x1f: a 31-byte CEA data block gives length 0 and loops forever | CONFIRMED, gone (e0a9ac5) | hang | upstream | S |
| SRD-082 | edid | edid/pd.py:230,233 | IndexError on a sequential 256-byte read | CONFIRMED, re-checked | crash | upstream | S |
| SRD-083 | edid | edid/pd.py:112,143 | IndexError on a second extension block (ext_cache holds one entry) | CONFIRMED, re-checked | crash | upstream | S |
| SRD-084 | edid | edid/pd.py:447 | AttributeError reading an extension without the base block | CONFIRMED, re-checked | crash | upstream | S |
| SRD-085 | edid | edid/pd.py:331 | analog signal-level mask 60 instead of 0x60 | CONFIRMED, re-checked | data | upstream | S |
| SRD-086 | edid | edid/pd.py:402-403,412-413 | chromaticity low bits masked then shifted out, always 0 | CONFIRMED, re-checked | data | upstream | S |
| SRD-087 | usb_request | usb_request/pd.py:230-232 | IndexError/struct.error on short SETUP data | CONFIRMED, gone (e0a9ac5) | crash | upstream | S |
| SRD-088 | usb_request | usb_request/pd.py | COMPLETE records timestamped at ss | CONFIRMED, not re-checked | data | upstream | S |
| SRD-089 | usb_power_delivery | usb_power_delivery/pd.py:400 | KeyError for revision-3 control message types 22-31 | CONFIRMED, re-checked | crash | upstream | S |
| SRD-090 | usb_power_delivery | usb_power_delivery/pd.py:255 | PPS RDO current mask 0x3f instead of 0x7f | CONFIRMED, re-checked | data | upstream | S |
| SRD-091 | usb_power_delivery | usb_power_delivery/pd.py:257 | Battery and Variable RDO decoding swapped | CONFIRMED, re-checked | data | upstream | S |
| SRD-092 | usb_power_delivery | usb_power_delivery/pd.py:330 | PPS power_limited read from bit 29 instead of 27 | CONFIRMED, re-checked | data | upstream | S |
| SRD-093 | usb_power_delivery | usb_power_delivery/pd.py:593,595 | start/end swapped in put for bitrate and binary outputs | CONFIRMED, re-checked | data | upstream | S |
| SRD-094 | hdcp | hdcp/pd.py:153-162 | IndexError (pop from empty list) on 1-byte status reads | CONFIRMED, re-checked | crash | upstream | S |
| SRD-095 | hdcp | hdcp/pd.py:170-176 | message IDs used as annotation classes; the engine rejects unregistered classes (type_decoder.c:95) | CONFIRMED, re-checked | crash | upstream | S |
| SRD-096 | spdif | spdif/pd.py | aux and sample annotations show the same value | CONFIRMED, not re-checked | data | upstream | S |
| SRD-097 | tdm_audio | tdm_audio/pd.py:62 | metadata hook misspelt 'metdatadata', so the samplerate is never received | CONFIRMED, re-checked | data | upstream | S |
| SRD-098 | tdm_audio | tdm_audio/pd.py:41,52 | 'channels' option never read (fixed MAX_CHANNELS) | CONFIRMED, re-checked | data | upstream | S |
| SRD-099 | tdm_audio | tdm_audio/pd.py | channel labels off by one | CONFIRMED, not re-checked | cosmetic | upstream | S |
| SRD-100 | i2s | i2s/pd.py:106-120 | WAV header hard-codes 16 kHz / 32-bit | CONFIRMED, re-checked | data | upstream | S |
| SRD-101 | i2s | i2s/pd.py | struct.error for word sizes above 32 bits | CONFIRMED, not re-checked | crash | upstream | S |
| SRD-102 | ieee488 | ieee488/pd.py:841 | has_data_n is a one-element list of a generator's truth value, so the missing-DIO check can never fire | CONFIRMED, re-checked | data | upstream | S |
| SRD-103 | ieee488 | ieee488/pd.py:222 | int compared against '[' and ']' strings, so brackets are never escaped | CONFIRMED, re-checked | cosmetic | upstream | S |
| SRD-104 | usb_packet / usb_request | usb_packet/pd.py:367; usb_request/pd.py:325 | substring tests like pidname in ('PRE') (string, not tuple) | CONFIRMED, re-checked | data | upstream | S |
| SRD-105 | usb_request / hdcp / usb_power_delivery | (outputs declarations) | declare outputs but never publish OUTPUT_PYTHON | CONFIRMED, not re-checked | api | upstream | S |
| SRD-106 | ac97 / i2s | ac97/pd.py:153; i2s/pd.py:98 | samplerate not checked before use (i2s guards its only use; ac97 only stores it) | recorded note, re-checked: no failing path seen | api | upstream | S |
| SRD-107 | ltc26x7 | ltc26x7/pd.py:88-90,113 | 'addr -= 0x04' goes negative for slave addresses 0x00-0x0F and convert_ternary_str loops forever (divmod(-1, 3)) | CONFIRMED, re-checked | hang | upstream | S |
| SRD-108 | ltc26x7 | ltc26x7/pd.py:126-127 | KeyError on undefined command/address nibbles | CONFIRMED, re-checked | crash | upstream | S |
| SRD-109 | lm75 | lm75/pd.py:186 | self.reg never assigned from the pointer byte | CONFIRMED, gone (1a67b98) | data | upstream | S |
| SRD-110 | lm75 | lm75/pd.py:94-100 | negative temperatures shown as 128-255 C | CONFIRMED, gone (1a67b98) | data | upstream | S |
| SRD-111 | lm75 | lm75/pd.py:133,138 | config bits CMP/INT and POL printed as 2/4 instead of 1 | CONFIRMED, re-checked | cosmetic | upstream | S |
| SRD-112 | lm75 | lm75/pd.py:54,94 | resolution option unused (9-bit only) | CONFIRMED, re-checked | data | upstream | S |
| SRD-113 | mcp230xx | mcp230xx/pd.py:28 | BANK1 register map uses i > 11 instead of i > 10 | CONFIRMED, re-checked | data | upstream | S |
| SRD-114 | rtc8564 | rtc8564/pd.py:224,250 | read/write date-time summary classes swapped (9 is read, 10 is write) | CONFIRMED, re-checked | data | upstream | S |
| SRD-115 | rtc8564 | rtc8564/pd.py:215,242 | register pointer never wraps; AttributeError past 0x0F | CONFIRMED, re-checked | crash | upstream | S |
| SRD-116 | mxc6225xu | mxc6225xu/pd.py:190,209 | AttributeError for registers >= 0x04 | CONFIRMED, re-checked | crash | upstream | S |
| SRD-117 | mxc6225xu | mxc6225xu/pd.py:138 | '=' instead of '+=' drops the PD text | CONFIRMED, re-checked | data | upstream | S |
| SRD-118 | mxc6225xu | mxc6225xu/pd.py | XOUT/YOUT printed unsigned | CONFIRMED, not re-checked | data | upstream | S |
| SRD-119 | tca6408a | tca6408a/pd.py:141,154 | AttributeError for pointer > 3 | CONFIRMED, re-checked | crash | upstream | S |
| SRD-120 | nunchuk | nunchuk/pd.py:127,187 | handle_reg_0x05 resets reg then the caller increments, shifting later reads | CONFIRMED, re-checked | data | upstream | S |
| SRD-121 | ds1307 | ds1307/pd.py:182 | 'RS' terse annotation shows the SQWE bit | CONFIRMED, re-checked | data | upstream | S |
| SRD-122 | ds1307 | ds1307/pd.py:191,255 | pointer-only write emits a date built from -1 fields | CONFIRMED, re-checked | data | upstream | S |
| SRD-123 | ds2408 | ds2408/pd.py:91-92,122-123 | first data byte of 0xF5/0xC3 never annotated | CONFIRMED, re-checked | data | upstream | S |
| SRD-124 | ds28ea00 | ds28ea00/pd.py:81 | commands after Skip ROM ignored | CONFIRMED, not re-checked | data | upstream | S |
| SRD-125 | mlx90614 | mlx90614/pd.py:63-76 | after repeated start expects ADDRESS WRITE / DATA WRITE, so reads take no value | CONFIRMED, re-checked | data | upstream | S |
| SRD-126 | caliper | caliper/pd.py:86 | self.samplerate unset (AttributeError) | CONFIRMED, gone (64ea7ff) | crash | upstream | S |
| SRD-127 | am230x | am230x/pd.py:51 | option default 'am230x' not among its values ('am230x/rht', 'dht11') | CONFIRMED, re-checked | api | upstream | S |
| SRD-128 | adxl345 | adxl345/pd.py:360-367 | dead branches (len < 0, miso checked twice); IndexError without MISO | CONFIRMED, re-checked | crash | upstream | S |
| SRD-129 | ade77xx / ltc242x / ad5626 / adns5020 | (decode() SPI unpack) | TypeError when MOSI or MISO is unassigned | CONFIRMED, not re-checked | crash | upstream | S |
| SRD-130 | pca9571 / tca6408a | pca9571/pd.py:65; tca6408a/pd.py:67 | flush() raises AttributeError when no packet arrived | CONFIRMED, re-checked | crash | upstream | S |
| SRD-131 | amulet_ascii | amulet_ascii/pd.py:297,379,415,452,554,611,697 | largely non-functional: undefined names (stage, decode_coords), missing methods (emit_add_bytes, handle_addr), uninitialised state, wrong putf arity; only KeyError caught | CONFIRMED, re-checked | crash | upstream | L |
| SRD-132 | numbers_and_state | numbers_and_state/pd.py:238 | 16-bit IEEE754 path subscripts a method, always returns None | CONFIRMED, re-checked | data | upstream | S |
| SRD-133 | numbers_and_state | numbers_and_state/pd.py:327 | bit 15 never detected | CONFIRMED, not re-checked | data | upstream | S |
| SRD-134 | numbers_and_state | numbers_and_state/pd.py | ENUM payload differs from its docstring | CONFIRMED, not re-checked | cosmetic | upstream | S |
| SRD-135 | numbers_and_state | numbers_and_state/pd.py:271,284 | mapping file opened relative to the working directory; .py mappings run through exec() (trusted option, by design) | CONFIRMED, re-checked | api | upstream | S |
| SRD-136 | rgb_led_ws281x | rgb_led_ws281x/pd.py:168-190 | TypeError for RGBW textorder with a 3-component wireorder | CONFIRMED, not re-checked | crash | upstream | S |
| SRD-137 | guess_bitrate / miller | guess_bitrate/pd.py; miller/pd.py | AttributeError/TypeError instead of SamplerateError without samplerate | CONFIRMED, gone (64ea7ff) | crash | upstream | S |
| SRD-138 | timing | timing/pd.py:41 | GHz branch unreachable ('if 1/t/1000/1000/1000:' missing '< 1') | CONFIRMED, re-checked | cosmetic | upstream | S |
| SRD-139 | maple_bus | maple_bus/pd.py:145 | frame_error uses annotation class 7 instead of 12 | CONFIRMED, re-checked | data | upstream | S |
| SRD-140 | pwm | pwm/pd.py:73 | META output described as frequency but carries average duty | CONFIRMED, re-checked | cosmetic | upstream | S |
| SRD-141 | nes_gamepad | nes_gamepad/pd.py:90 | docstring says MOSI, code reads MISO; TypeError when MISO unassigned | CONFIRMED, re-checked | crash | upstream | S |
| SRD-142 | dcf77 | dcf77/pd.py:278 | datebits not reset on resync | CONFIRMED, re-checked | data | upstream | S |
| SRD-143 | dcf77 | dcf77/pd.py:215 | weekday 0 shown as Sunday (day_name[-1]) | CONFIRMED, re-checked | data | upstream | S |
| SRD-144 | z80 | z80/pd.py:322 | EX (SP),HL read/write ordering | PLAUSIBLE, not re-checked | data | upstream | S |
| SRD-145 | max72xx | max72xx/pd.py:120 | CS polarity assumption | PLAUSIBLE, not re-checked | data | upstream | S |
| SRD-146 | morse | morse/pd.py | skip 0 with the fallback samplerate | PLAUSIBLE, not re-checked | data | upstream | S |
| SRD-147 | cc1101 / nrf905 / st25r39xx_spi | cc1101/pd.py:254,278; nrf905/pd.py:274,298; st25r39xx_spi/pd.py:305,329 | raise ChannelError, which is neither defined nor imported (NameError) | CONFIRMED, re-checked | crash | upstream | S |
| SRD-148 | cc1101 / st25r39xx_spi | cc1101/pd.py:154,161; st25r39xx_spi/pd.py:164,172,213 | warnings use an undefined 'pos' (NameError) | CONFIRMED, re-checked | crash | upstream | S |
| SRD-149 | st25r39xx_spi | st25r39xx_spi/pd.py:206 | 'b >= 0x0C' should be 0xC0, so 0x81-0xBE decode as direct commands | CONFIRMED, re-checked | data | upstream | S |
| SRD-150 | cc1101 | cc1101/pd.py:150,206 | single reads returned as 'Read' but checked as 'Single read', labelled TX FIFO | CONFIRMED, re-checked | data | upstream | S |
| SRD-151 | nrf905 | nrf905/pd.py:209 | TypeError on every CHANNEL_CONFIG (cmd[0] on an int) | CONFIRMED, re-checked | crash | upstream | S |
| SRD-152 | nrf905 | nrf905/pd.py:173 | IndexError on bare commands | CONFIRMED, not re-checked | crash | upstream | S |
| SRD-153 | nrf24l01 | nrf24l01/pd.py:108 | xn297 option mutates the module-level register table for all instances | CONFIRMED, re-checked | data | upstream | S |
| SRD-154 | mrf24j40 | mrf24j40/pd.py:159 | keeps 2 leftover bytes across transactions | CONFIRMED, not re-checked | data | upstream | S |
| SRD-155 | rfm12 | rfm12/pd.py:252 | undefined 'pattern' for command 0xCE (NameError) | CONFIRMED, re-checked | crash | upstream | S |
| SRD-156 | rfm12 | rfm12/pd.py:306 | dB value shown as the raw index | CONFIRMED, not re-checked | data | upstream | S |
| SRD-157 | rfm12 | rfm12/pd.py | annotation marker offsets wrong | CONFIRMED, not re-checked | cosmetic | upstream | S |
| SRD-158 | pan1321 | pan1321/pd.py:86 | ValueError when the data contains commas (split unpack) | CONFIRMED, re-checked | crash | upstream | S |
| SRD-159 | em4305 | em4305/pd.py:264 | login password annotated at write positions | CONFIRMED, not re-checked | data | upstream | S |
| SRD-160 | ir_nec / ir_sirc | ir_nec/pd.py; ir_sirc/pd.py | self.samplerate never initialised (AttributeError) | CONFIRMED, gone (64ea7ff) | crash | upstream | S |
| SRD-161 | ook | ook/pd.py | preamlen=0 never syncs | CONFIRMED, not re-checked | data | upstream | S |
| SRD-162 | ook_oregon | ook_oregon/pd.py | IndexError on short known-type packets | CONFIRMED, not re-checked | crash | upstream | S |
| SRD-163 | ook_oregon | ook_oregon/pd.py:151 | edits ook's payload start samples in place (shared list) | CONFIRMED, re-checked | data | upstream | S |
| SRD-164 | qi | qi/pd.py:138 | putp called with two arguments (TypeError) | CONFIRMED, re-checked | crash | upstream | S |
| SRD-165 | qi | qi/pd.py:141 | power class shifted by 7 instead of 6 | CONFIRMED, re-checked | data | upstream | S |
| SRD-166 | qi | qi/pd.py:162 | %-format with a list slice raises TypeError on 0x81 packets | CONFIRMED, re-checked | crash | upstream | S |
| SRD-167 | qi | qi/pd.py:173 | checksum errors use the OK annotation class (6) | CONFIRMED, re-checked | data | upstream | S |
| SRD-168 | ir_rc5 | ir_rc5/pd.py:182 | trailing edge taken as the next start bit | PLAUSIBLE, not re-checked | data | upstream | S |
| SRD-169 | ook | ook/pd.py | differential Manchester timeout handling | PLAUSIBLE, not re-checked | data | upstream | S |
| SRD-170 | ook_vis | ook_vis/pd.py | unchecked sync offset | PLAUSIBLE, not re-checked | data | upstream | S |
| SRD-171 | sae_j1850_vpw | sae_j1850_vpw/pd.py:120,123 | handle_databytes uses undefined ss/es (NameError on mode-1 frames) | CONFIRMED, re-checked | crash | upstream | S |
| SRD-172 | can | can/pd.py:171-172 | is_valid_crc always returns True (CRC errors never reported) | CONFIRMED, gone (e0a9ac5) | data | upstream | M |
| SRD-173 | can | can/pd.py:207-208 | CAN FD CRC value includes the stuff-count bits | CONFIRMED, gone (e0a9ac5) | data | upstream | S |
| SRD-174 | modbus | modbus/pd.py:837,884 | declares outputs ['modbus'] but registers only OUTPUT_ANN | CONFIRMED, re-checked | api | upstream | S |
| SRD-175 | modbus | modbus/pd.py:350,629 | function set {21, 21, 24, 43} drops 20 | CONFIRMED, re-checked | data | upstream | S |
| SRD-176 | modbus | modbus/pd.py:324 | 'Slave ID {} is invalid' lacks .format | CONFIRMED, re-checked | cosmetic | upstream | S |
| SRD-177 | modbus | modbus/pd.py:368,388,420,429,446,455,479,522,547,691,733,823 | typo self.mimumum_length disables length checks | CONFIRMED, re-checked | data | upstream | S |
| SRD-178 | modbus | modbus/pd.py:610-635 | mixed if/elif dispatch reports over-long frames as unknown functions | CONFIRMED, re-checked | data | upstream | S |
| SRD-179 | modbus | modbus/pd.py (reference()) | register numbering for functions 3/4 | PLAUSIBLE, gone (1a67b98) | data | upstream | S |
| SRD-180 | plugtrx (sfp/xfp) | common/plugtrx/mod.py:141-143 | missing commas merge three table entries, shifting later labels | CONFIRMED, re-checked | data | upstream | S |
| SRD-181 | xfp | xfp/pd.py:216 | TypeError formatting thresholds ('%d' % name) | CONFIRMED, re-checked | crash | upstream | S |
| SRD-182 | xfp | xfp/pd.py:197 | off-by-one alarm positions | CONFIRMED, not re-checked | data | upstream | S |
| SRD-183 | xfp | xfp/pd.py:170 | wrong TX bias current scale | CONFIRMED, re-checked | data | upstream | S |
| SRD-184 | xfp | xfp/pd.py:320 | mis-indented bit shift in serial-encoding loop | CONFIRMED, re-checked | data | upstream | S |
| SRD-185 | xfp | xfp/pd.py:157 | vendor characters annotated at one position | CONFIRMED, not re-checked | cosmetic | upstream | S |
| SRD-186 | xfp | xfp/pd.py | byte counter not aligned to the address pointer | PLAUSIBLE, not re-checked | data | upstream | S |
| SRD-187 | xy2-100 | xy2-100/pd.py:169 | 18-bit position decoded from 16 bits | CONFIRMED, re-checked | data | upstream | S |
| SRD-188 | mdio | mdio/pd.py:214 | invalid Clause 22 opcode 11 never flagged | CONFIRMED, re-checked | data | upstream | S |
| SRD-189 | mdio | mdio/pd.py:144-151 | accumulates broken preambles | CONFIRMED, not re-checked | data | upstream | S |
| SRD-190 | lin | lin/pd.py:152-154 | TypeError on empty header (sync None subscripted) | CONFIRMED, re-checked | crash | upstream | S |
| SRD-191 | pjdl | pjdl/pd.py | self.samplerate never initialised (AttributeError) | CONFIRMED, gone (64ea7ff) | crash | upstream | S |
| SRD-192 | pjon | pjon/pd.py:565-567 | stops decoding after a zero-length payload descriptor | CONFIRMED, re-checked | data | upstream | S |
| SRD-193 | enc28j60 | enc28j60/pd.py:142; enc28j60/lists.py:50 | compares with '-' while lists.py uses an em dash, so the invalid-register warning never fires | CONFIRMED, re-checked | data | upstream | S |
| SRD-194 | dmx512 | dmx512/pd.py | last packet never emitted | CONFIRMED, not re-checked | data | upstream | S |
| SRD-195 | can | can/pd.py | rate-switch (FD BRS) re-anchoring | PLAUSIBLE, not re-checked | data | upstream | M |
| SRD-196 | flexray | flexray/pd.py | overwrites self.id | PLAUSIBLE, not re-checked | data | upstream | S |

## Summary

196 rows from the 13 findings: 157 still open, 39 gone.

Counts by Class x Party. Each cell is all rows, with the gone rows in brackets.

| Class | first | upstream | total |
|---|---|---|---|
| crash | 3 (3 gone) | 59 (13 gone) | 62 |
| hang | 0 | 3 (1 gone) | 3 |
| data | 2 (2 gone) | 98 (17 gone) | 100 |
| api | 2 | 16 (3 gone) | 18 |
| cosmetic | 1 | 12 | 13 |
| total | 8 (5 gone) | 188 (34 gone) | 196 |

Open: 46 crash, 2 hang, 81 data, 15 api, 13 cosmetic. All open
first-party rows are either non-decoder items (SRD-011 requirement wording,
SRD-017 libirmp packaging) or the inert arp output declaration (SRD-022).
None of the ATK-Logic decoder data or crash defects is still open.

Gone (39): SRD-016, 018, 019, 020, 021, 023, 034, 041, 070, 079, 080, 109,
110, 126, 137, 160, 179, 191 before the pre-freeze fixes; SRD-001 and 004
(`bd31913`) and the other 19 rows of the top 20 below (`e0a9ac5`) in them. SRD-021 is only mitigated: arp and ipv4 now
validate their own header, but ethernet still passes up no EtherType.
SRD-014 (ir_irmp missing samplerate) was not covered by 64ea7ff and is
still open.

### Top 20 chosen for fixing before the baseline freeze, all done

1. SRD-001 engine send_eof: flush() runs concurrently with the worker for every decoder. The race can make baseline output nondeterministic.
2. SRD-004 engine: an uncleared Python exception from metadata(), flush() or reset() is left pending and can break the next call. This affects every decoder.
3. SRD-172 can: is_valid_crc always returns True, so a baseline would freeze "no CRC error" for corrupt frames.
4. SRD-173 can: the FD CRC value includes the stuff-count bits, so every CAN FD frame shows a wrong CRC field.
5. SRD-033 spi: cs_was_deasserted can never become true, so CS-framing output is wrong. spi is the most-stacked bus decoder.
6. SRD-037 i2cdemux: crashes on any capture that starts mid-transfer, which is common in real captures.
7. SRD-061 jtag (with SRD-062 cjtag): EXIT1->PAUSE excursions add spurious bits to the DR/IR bitstrings.
8. SRD-063 jtag: UPDATE-DR is emitted before the scan's bitstrings, so every stacked decoder (jtag_ejtag) sees the previous scan.
9. SRD-068 swd: strict_start=yes crashes at the first line reset.
10. SRD-042 eeprom24xx: 'RESTART' vs 'START REPEAT' means sequential current-address reads are never decoded.
11. SRD-043 eeprom24xx: write and read classification ignores addr_bytes, mislabelling every 2-address-byte part (24C32 and up).
12. SRD-044 eeprom24xx: an address-only write on 2-address-byte parts raises IndexError and stops the decoder.
13. SRD-048 spiflash: atmel parts never get an RDID/RES/REMS device name because the KeyError is silently swallowed.
14. SRD-049 spiflash: WRSR takes the write-latch state from MISO, so the decoded WEL state is wrong.
15. SRD-050 sdcard_spi: R1 address-error and parameter-error flags are read from bit 4, so error responses decode wrong.
16. SRD-051 sdcard_spi: any unknown ACMD raises AttributeError and stops the decoder.
17. SRD-052 sdcard_spi: a second CMD17 block read never completes, so multi-read captures lose data.
18. SRD-087 usb_request: short SETUP data crashes the request layer of the USB stack.
19. SRD-081 edid: a CEA data block with length bits 0x1f loops forever (hang), a size-S fix.
20. SRD-030 parallel: buses wider than 8 bits raise OverflowError on any word above 255.

Runners-up: SRD-107 ltc26x7 (hang, S) and SRD-014 ir_irmp (crash, S, the
same fix as 64ea7ff). SRD-015 ir_irmp is an inferred deadlock with two
instances. SRD-002/007 are engine leaks and dangling pointers on
destroy/unload; they matter to PulseView reload paths more than to decode
output.
