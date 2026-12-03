# PulseView known defects

Status on 2026-12-03, after the pre-freeze fixes (`94d4054`, `89858b4`):
107 rows, 19 gone, 1 not reproduced (PV-001), 87 open. An open row is
behavior the migration baseline records as it is; a gone row names the commit
that fixed it.

Source: the 16 "Finding" log lines in `.agentic/tasks/TASK-736a1760.md`
(AEGIS adoption, 2026-12-02). Each finding is split into one row per defect,
with duplicates merged. Every row was checked against the code as it stands
after `eeb6779` and `6e9c159` (2026-12-03). Paths are relative to
`05_Software/pulseview/`.

Legend
- Evidence: the label recorded in the finding (OBSERVED, CONFIRMED, INFERRED,
  PLAUSIBLE). "re-checked" means the cited code still shows the defect.
  "gone (<commit>)" means that commit fixed it; "not reproduced" means the
  suspected failure does not occur. "pinned" means a characterization test
  in `test/` asserts the current (defective) behaviour, so fixing the defect
  also means updating that test.
- Class: crash, hang, race, data, ui, cosmetic. Memory leaks are filed as `ui`
  with "(leak)" in the description. Build, packaging, documentation and licence
  items are filed as `cosmetic`.
- Testable headless: yes / hard / no as briefed. `n/a` means the item is not
  runtime behaviour (build, packaging, docs, licence).
- Size: S = local fix of a few lines; M = several functions or a design change;
  L = cross-component.

| ID | Component | File:line (current) | Defect (one line) | Evidence | Class | Testable headless | Size |
|---|---|---|---|---|---|---|---|
| PV-001 | app-shell | main.cpp:235 (context created at :296) | `-l/--loglevel` calls `context->set_log_level()` before `sigrok::Context::create()`, so any use of `-l` dereferences a null shared_ptr. The NSIS "PulseView (Debug)" shortcut passes `-l 5` (contrib/pulseview_cross.nsi.in:199), so that shortcut crashes at start | OBSERVED (packaging effect INFERRED); not reproduced (94d4054) | crash | yes (run binary offscreen with `-l 5`) | S |
| PV-002 | app-shell | main.cpp:209, :261-262 | `--log-to-stdout` (no_argument) uses the same code `'s'` as `--settings`, so `open_setup_file = optarg` assigns a null `char*` to std::string (UB/throw). The option is also missing from `usage()` | OBSERVED; gone (94d4054) | crash | yes (run binary offscreen) | S |
| PV-003 | app-shell | pv/globalsettings.cpp:211-212 | `apply_theme()` uses `Themes.at(stored int)`; an out-of-range `General_Theme` value throws `std::out_of_range` at start | INFERRED; re-checked | crash | yes | S |
| PV-004 | app-shell | pv/globalsettings.cpp:407-420 | Saved timestamps are Boost text archives. A Boost version change during migration may make old archives unreadable, and `restore_timestamp` then silently maps them to zero (a migration risk, not a defect today) | INFERRED; re-checked | data | yes (existing test `timestamp_round_trips_through_text_archive`) | S |
| PV-005 | session | pv/metadata_obj.cpp:32-36 | `MetadataValueNames` is missing a comma (`"end_sampletext"`, null) | OBSERVED; gone (eeb6779) | data | yes | S |
| PV-006 | session | pv/metadata_obj.cpp:94, :106, :124 | New ids are `objects_.size()` and `object(id)`/`delete_object(id)` index the deque by id, so ids and positions diverge after a delete (wrong object, or `out_of_range`). `erase` also invalidates pointers handed to observers | INFERRED; gone (94d4054); pinned by `test/metadata_obj.cpp` `ids_are_list_positions_and_repeat_after_delete` | crash | yes | M |
| PV-007 | session | pv/storesession.cpp:118, :134-135 | StoreSession saves only the first segment of each channel (`lsegments.front()` / `asegments.front()`), so a multi-segment capture is truncated in the .sr file | OBSERVED; gone (89858b4) | data | yes (demo driver with frames, then store) | M |
| PV-008 | session | pv/storesession.cpp:274 | Every analog channel is written as `Quantity::VOLTAGE` / `Unit::VOLT`, whatever its real quantity | OBSERVED; gone (94d4054) | data | yes | S |
| PV-009 | session | pv/storesession.cpp:114-313 (error_ writes) vs :89-90 | `store_proc` writes `error_` without `mutex_`, while `error()` reads it under the lock | OBSERVED; re-checked | race | hard | S |
| PV-010 | session | pv/storesession.cpp:319 | `store_successful()` is emitted even after `error_` was set, so a failed save is reported as successful | OBSERVED; gone (94d4054) | data | yes | S |
| PV-011 | session | pv/session.cpp:1487-1488 (TODO) | `feed_in_trigger` computes the trigger time from the summed sample count of all segments, not the current segment, so triggers in segment >0 are offset | INFERRED; gone (89858b4) | data | yes (demo driver soft trigger + frames) | M |
| PV-012 | session | pv/session.cpp:444-445 | `restore_setup` uses `views_.at(assoc_view)`, which throws on a .pvs whose view index exceeds the restored views | OBSERVED; re-checked | crash | yes (crafted QSettings) | S |
| PV-013 | session | pv/devices/inputfile.hpp:77; inputfile.cpp:50-68, :130 | `ifstream *f` is not initialised in either constructor (`run()` tests `if (!f)` at :166); it leaks if the device is destroyed between `open()` and `run()`, and a second `open()` overwrites it | OBSERVED; re-checked | crash | yes | S |
| PV-014 | properties | pv/prop/int.cpp:173-193 | A floating GVariant from `g_variant_new_*` is wrapped by `Glib::VariantBase(new_value)` without take-a-copy, relying on glibmm sinking it. glibmm-2.68 may differ from 2.4 (leak or double unref) | INFERRED; re-checked (code), glibmm behaviour unverified | crash | yes (offscreen Int property on demo device) | S |
| PV-015 | signal-data | pv/data/signalbase.cpp:275-277 | `set_data` disconnected the new container instead of the old one, with a mismatched signature | OBSERVED; gone (eeb6779; test `replaced_data_is_no_longer_forwarded`) | data | yes | S |
| PV-016 | signal-data | pv/data/logicsegment.cpp:380 | `append_subsignal_payload` ORs `input << index` into a uint8_t, so channels with index >= 8 are dropped (should be `index % 8`). There is no caller today | OBSERVED; re-checked (existing test covers only 3 channels) | data | yes | S |
| PV-017 | signal-data | pv/data/logicsegment.cpp:568 | `get_subsampled_edges` reads `get_unpacked_sample(end)` with `end == sample_count`, one sample past the data. The `+7` chunk padding (#1284) hides it | INFERRED; re-checked | crash | yes (ASan) | S |
| PV-018 | signal-data | pv/data/segment.cpp:112-136 | After `free_unused_memory` an append overran the shrunk chunk | INFERRED; gone (eeb6779) | crash | yes | S |
| PV-019 | signal-data | pv/data/analogsegment.cpp:54-55 | AnalogSegment min/max start at 0, so an all-positive or all-negative signal's range always includes 0. This shifts the "Signal average" A2L threshold and therefore the converted logic | OBSERVED; gone (89858b4); pinned by `test/data/analogsegment_envelope.cpp` `range_starts_at_zero_for_positive_signals` | data | yes | S |
| PV-020 | signal-data | pv/data/signalbase.cpp:782, :843, :899-905, :917-921 | The conversion thread waits on `conversion_input_cond_` with no predicate, and data notifies are sent without the mutex, so a "new data" or "segment completed" wakeup can be lost and conversion stalls until the next notify. The stop path was fixed in eeb6779 | INFERRED; re-checked (partly fixed) | race | hard | S |
| PV-021 | math-signal | pv/data/mathsignal.cpp:51-86 | `sample()` cached the first resolved signal for every name | OBSERVED; gone (eeb6779; test `sample_function_resolves_each_signal_it_names`) | data | yes | S |
| PV-022 | math-signal | pv/data/mathsignal.cpp:95-105, :128-129 | `custom_sample_rate_` and `custom_sample_count_` are not initialised in the constructor, but `save_settings` writes them, so garbage goes into the .pvs | OBSERVED; gone (94d4054) | data | yes (`settings_round_trip` style) | S |
| PV-023 | math-signal | pv/views/trace/mathsignal.cpp:319-335, :346-349 | The popup's "Number of Samples" handler is empty and "Sample rate" has no connection, so a custom rate or count can only come from a .pvs | OBSERVED; re-checked | ui | hard | M |
| PV-024 | math-signal | pv/views/trace/mathsignal.cpp:351-356 (dialog accept :277-280) | After OK in MathEditDialog the popup's expression line edit keeps the old text, because nothing connects `expression_changed` back to the popup | INFERRED; re-checked | ui | hard | S |
| PV-025 | math-signal | pv/application.cpp:39 vs pv/data/mathsignal.hpp:23-31 | `application.cpp` includes exprtk without the three configuration macros (a latent ODR mismatch; today only `information::date` is used) | OBSERVED; re-checked | cosmetic | n/a | S |
| PV-026 | decode-data | pv/data/decodesignal.cpp:1829-1838 | `logic_output_callback` stores a uint16/32/64 value into one uint8_t element, so decoder logic outputs with more than 8 channels lose every byte but the first | OBSERVED; gone (94d4054) | data | yes (test decoder with >8 logic outputs) | S |
| PV-027 | decode-data | pv/data/decodesignal.cpp:1883-1887 | `on_input_segment_completed` notifies the mux thread only when it is NOT running (inverted condition), so segment completion is seen only on the next data or timeout path | OBSERVED; re-checked | hang | hard | S |
| PV-028 | decode-data | pv/data/decodesignal.cpp (resume_decode) | `resume_decode` unlocked a mutex it did not hold, and `decode_paused_` was uninitialised | OBSERVED; gone (6e9c159; tests `paused_decode_waits_for_resume`, `restarting_a_paused_decode_never_hangs`) | hang | yes | S |
| PV-029 | decode-data | pv/data/decode/decoder.cpp:262-268 | `get_row_by_id` checks `id > rows_.size()` instead of `>=` (out-of-bounds row) | OBSERVED; gone (94d4054) | crash | yes | S |
| PV-030 | decode-data | pv/data/decodesignal.cpp:663-671, :703-711 | `get_merged_binary_data_chunks_by_sample/_by_offset` dereference `bin_class` without a null check when the class is absent | OBSERVED; gone (94d4054) | crash | yes | S |
| PV-031 | decode-data | pv/data/decode/decoder.cpp:219-231 (ids from decodesignal.cpp:1032-1078) | `init_pin_states` is sized to the decoder's own channel count but indexed by the stack-global `ch->id`, out of bounds for channels of a non-first decoder | INFERRED; re-checked | crash | yes (stack whose upper decoder has channels) | S |
| PV-032 | decode-data | pv/data/decode/rowdata.cpp:110-121 | Text lists are shared by first text only, so two annotations with the same first text but different alternatives show the first one's alternatives (also in exports) | INFERRED; re-checked (the source comment states this assumption) | data | yes | M |
| PV-033 | decode-data | pv/data/decodesignal.cpp:127-147 | `remove_decoder` leaves the removed decoder's logic output signals in the session | INFERRED; re-checked | data | yes | M |
| PV-034 | decode-data | pv/data/decodesignal.cpp:1607 vs :573-588 | `segments_` (a deque) is appended by the decode thread while GUI-thread readers such as `get_annotation_count` take no lock | INFERRED; re-checked | race | hard | M |
| PV-035 | trace-signals | pv/views/trace/logicsignal.cpp:611-624 | `get_icon`/`get_pixmap` call `QCache::take()`, which removes the entry, so nothing stays cached and each call leaks a QIcon or QPixmap (leak) | OBSERVED; re-checked | ui | yes | S |
| PV-036 | trace-signals | pv/views/trace/analogsignal.cpp:1095-1096, :1169 | `on_conv_threshold_changed` treats `findText()` (an index) as user data and passes the combo index as the preset id; picking the custom entry stores preset 5, which has no thresholds (they read as 0, also in the .pvs) | OBSERVED; re-checked | data | hard | S |
| PV-037 | trace-signals | pv/views/trace/analogsignal.cpp:374 | `paint_grid` draws the negative minor grid only when `pos_vdivs_ > 0` (copy of the positive condition) | OBSERVED; re-checked | cosmetic | hard | S |
| PV-038 | trace-signals | pv/views/trace/analogsignal.cpp:94, :726, :828 | Comment `MaxScaleIndex = 10 // 1000 units/div` is wrong; the loops stop at index 9, which is already 1000 V/div | OBSERVED; re-checked | cosmetic | n/a | S |
| PV-039 | decoder-views | pv/views/decoder_binary/view.cpp:361; pv/views/tabular_decoder/view.cpp:455-457 | `disconnect(signal_, SIGNAL(...))` resolves to `QObject::disconnect(receiver, method)` on the view, so the old decode signal stays connected and duplicate connections build up on each decoder switch | OBSERVED; re-checked | ui | hard | S |
| PV-040 | decoder-views | pv/views/tabular_decoder/view.cpp:404, :430 | CSV export places separators with `i < count-1` over all columns including the hidden "End Sample" column, so every line ends with a trailing comma | OBSERVED; gone (94d4054) | data | yes (offscreen view + save) | S |
| PV-041 | decoder-views | pv/views/decoder_binary/QHexView.cpp:548 | The Home key computes `cursorPos_ OR (cursorPos_ % 32)` and does not move the cursor | OBSERVED; re-checked | ui | hard | S |
| PV-042 | decoder-views | pv/views/decoder_binary/QHexView.cpp:163-176 | `get_selection` adds one byte to the end, so Save writes one byte more than is highlighted, while Ctrl+C copies the right amount | OBSERVED; gone (94d4054) | data | yes (offscreen QHexView) | S |
| PV-043 | decoder-views | pv/views/decoder_binary/view.cpp:158 (+ QHexView) | The "Show data as" combo is unconnected and `MemoryEmulationMode` is never used | OBSERVED | ui | hard | S |
| PV-044 | decoder-views | pv/views/decoder_binary/view.cpp:276, :316 | Save failures on `file.open()` are silent | OBSERVED; re-checked | ui | hard | S |
| PV-045 | decoder-views | pv/views/trace/decodetrace.cpp:266 (ctor ~:140-160) | `visible_rows_` is read in `v_extents` before it is initialised | OBSERVED; re-checked | ui | hard | S |
| PV-046 | decoder-views | pv/views/trace/decodetrace.cpp:1447 | `rows_` is a deque erased in the middle while row widgets keep raw `DecodeTraceRow*` (dangling pointer) | OBSERVED; re-checked | crash | hard | M |
| PV-047 | decoder-views | pv/views/trace/decodetrace.cpp (show-row actions) | "Show this row" maps by a stale row index | OBSERVED | ui | hard | S |
| PV-048 | decoder-views | pv/views/trace/decodetrace.cpp:486-543 | Context-menu QActions are parented to the trace and accumulate on each right-click (leak) | OBSERVED; re-checked | ui | hard | S |
| PV-049 | decoder-views | pv/views/trace/decodetrace.cpp:856 | `draw_instant` uses `min(text_width, 0)`, so the label width ignores the text | OBSERVED; re-checked | cosmetic | hard | S |
| PV-050 | decoder-views | pv/views/tabular_decoder/view.cpp:144-145 | Enter with no current row dereferences a null annotation (release builds) | OBSERVED; re-checked | crash | hard | S |
| PV-051 | decoder-views | pv/views/tabular_decoder/model.cpp:82-85 | The Time column divides by the sample rate before checking it for zero | OBSERVED; re-checked | ui | yes (model only) | S |
| PV-052 | decoder-views | pv/views/tabular_decoder/model.cpp:114, :134 | Sample 0 is never highlighted (`> 0` instead of `>= 0`) | OBSERVED; re-checked | ui | yes (model only) | S |
| PV-053 | decoder-views | pv/subwindows/decoder_selector/item.cpp:29, :49; subwindow.cpp:90-91 | The item tree uses shared_ptr in both directions (never freed), and the model and proxy have no QObject parent (leak) | OBSERVED; re-checked | ui | hard | S |
| PV-054 | decoder-views | pv/subwindows/decoder_selector/subwindow.cpp:285+ | When no decoder provides a required input, the selector still emits a stack whose bottom decoder does not take logic | OBSERVED | data | hard | M |
| PV-055 | decoder-views | pv/views/trace/decodetrace.cpp:1735-1743, :1761-1769 | Cursor-range export converts cursor time to samples with the session sample rate and does not subtract the decode signal's start time | INFERRED; re-checked | data | hard | S |
| PV-056 | trace-view | pv/views/trace/view.cpp:2002-2003, :615-618 | Disputed: "trigger is zero time" never takes effect after an acquisition starts, because `set_zero_position(0)` marks the zero as user-set and blocks later resets; the offset is then saved as custom. Needs an owner ruling | OBSERVED; re-checked | ui | yes (offscreen View + demo capture) | S |
| PV-057 | trace-view | pv/views/trace/standardbar.cpp:96-97 | "Show Cursors" is connected to `on_actionSDMSingle_triggered`, so showing cursors switches to single-segment mode, and the "Display a single segment" entry does nothing | OBSERVED; re-checked | ui | yes (trigger QAction offscreen) | S |
| PV-058 | trace-view | pv/views/trace/view.cpp:1659 | `hover_widget_` is never the View, so snapping never sees a signal under the mouse and always searches all signals | OBSERVED; re-checked | ui | hard | S |
| PV-059 | trace-view | pv/views/trace/view.cpp:127+ (ctor), :550, :1579-1590, :2051 | `sticky_events_` and `saved_v_offset_` are uninitialised; `restoring_state_` stays true until a capture stops, so every Show event re-applies the saved vertical offset | OBSERVED (effect INFERRED); re-checked | ui | hard | S |
| PV-060 | trace-view | pv/views/trace/header.cpp:171-175 | Ctrl+G with nothing selected calls `front()` on an empty vector | OBSERVED; re-checked | crash | hard | S |
| PV-061 | trace-view | pv/views/trace/view.cpp:1608; ruler.cpp:151; header.cpp:130; trace.cpp:213 | Context menus, their QActions and margin popups are created on each click and never deleted (leak) | OBSERVED; re-checked | ui | hard | M |
| PV-062 | trace-view | pv/views/trace/ruler.cpp:402, :407 (viewwidget.cpp:283) | "Create marker here"/"Set as zero point" use `mouse_down_point_`, which is reset to INT_MIN on release; where the menu opens on release, the marker lands off-screen | INFERRED; re-checked | ui | hard | S |
| PV-063 | trace-view | pv/views/trace/view.cpp (scale/scroll paths) | Scale is not clamped on drag, Shift/horizontal wheel, pinch or restore, and the long-capture scrollbar mapping is not reversible (h-scroll jumps) | OBSERVED | ui | hard | M |
| PV-064 | trace-view | pv/views/trace/view.cpp:373-379 | `add_signalbase` pushes a null trace for an unknown signal type in release builds | OBSERVED; re-checked | crash | yes | S |
| PV-065 | trace-view | pv/views/trace/view.cpp:1505 | `determine_time_unit` dereferences `base()->data()` without a check | OBSERVED; re-checked | crash | yes | S |
| PV-066 | trace-view | pv/views/trace/view.cpp:1764-1766, :2018 | `Key_View_StickyScrolling` changes (MainWindow "S" shortcut) have no effect during an acquisition | OBSERVED | ui | hard | S |
| PV-067 | trace-view | pv/views/trace/ruler.cpp | The ruler hover arrow ignores `Key_View_ShowHoverMarker` | OBSERVED | ui | hard | S |
| PV-068 | trace-view | pv/views/trace/flag.cpp:48-51 | The Flag copy constructor drops `text_` (no copy call site found today) | OBSERVED; re-checked | data | yes | S |
| PV-069 | trace-view | pv/views/trace/cursorpair.cpp:340 | The cursor readout computes `1/0` Hz for a zero interval | OBSERVED; re-checked | ui | yes | S |
| PV-070 | ui-dialogs | pv/toolbars/mainbar.cpp:474-521 (config_get :509) | `update_sample_count_selector` calls `config_get(LIMIT_SAMPLES)` outside try/catch while `updating_sample_count_` is set, so a driver error leaves the count control frozen | OBSERVED; re-checked | ui | no (failing driver) | S |
| PV-071 | ui-dialogs | pv/toolbars/mainbar.cpp:403, :428 | A failing `config_list(SAMPLERATE)` leads to `g_variant_lookup_value` on a null dict | OBSERVED; re-checked | crash | no (failing driver) | S |
| PV-072 | ui-dialogs | pv/toolbars/mainbar.cpp (device change) | Device-option and channel popups are rebuilt twice per device change and the old ones are never deleted, despite the comment (leak) | OBSERVED | ui | hard | S |
| PV-073 | ui-dialogs | pv/toolbars/mainbar.hpp:97-111 | Six MainBar methods are declared but never defined | OBSERVED; re-checked | cosmetic | n/a | S |
| PV-074 | ui-dialogs | pv/toolbars/mainbar.cpp:691 | Export file filters join extensions with `", *."` instead of a space, so multi-extension filters do not match | INFERRED; re-checked | ui | hard | S |
| PV-075 | ui-dialogs | pv/toolbars/mainbar.cpp:646-679 | "Save Selected Range" accepts an end before the start | OBSERVED | data | yes (StoreSession with reversed range) | S |
| PV-076 | ui-dialogs | pv/toolbars/mainbar.cpp:141-174 (setup actions) | Session Setup save and restore report no I/O errors and never update the remembered directory | OBSERVED | ui | hard | S |
| PV-077 | ui-dialogs | pv/dialogs/connect.cpp:69, :195 | The initially selected driver never gets its serial port list | OBSERVED | ui | hard | S |
| PV-078 | ui-dialogs | pv/dialogs/connect.cpp:104-122 (scan) | TCP with an empty host silently scans without a conn string | OBSERVED | ui | hard | S |
| PV-079 | ui-dialogs | pv/dialogs/settings.cpp:830 | A log level change bypasses GlobalSettings, so Cancel does not revert it and it is not persisted | OBSERVED; re-checked | ui | hard | S |
| PV-080 | ui-dialogs | pv/dialogs/settings.cpp:191 | The pop-out log window has no parent | OBSERVED; re-checked | ui | hard | S |
| PV-081 | ui-dialogs | pv/dialogs/settings.cpp:660, :691 | Cancel after a theme change does not re-apply the restored theme | INFERRED | ui | hard | S |
| PV-082 | ui-dialogs | pv/dialogs/settings.cpp | The Settings dialog has no window title | OBSERVED | cosmetic | hard | S |
| PV-083 | ui-dialogs | pv/popups/channels.cpp:99 | A `break` at the first group channel without a signal drops the rest of the group into the ungrouped sections | OBSERVED; re-checked | ui | yes (offscreen popup with demo session) | S |
| PV-084 | ui-dialogs | pv/popups/channels.cpp | Each toggle sets `enabled` two or three times | OBSERVED | ui | hard | S |
| PV-085 | ui-dialogs | pv/popups/channels.cpp:451, :484 | The "Non-changing" filters compute `get_sample_count() - 1` on an empty segment (uint64 underflow) | OBSERVED; re-checked | crash | yes (offscreen popup, empty segment) | S |
| PV-086 | ui-dialogs | pv/subwindows/subwindowbase.cpp:71-73 | `clear_signalbases` disconnects slots the class never declares (runtime warnings) | OBSERVED; re-checked | cosmetic | yes | S |
| PV-087 | ui-widgets | pv/widgets/devicetoolbutton.cpp:126, :134 | `on_action` builds `shared_ptr<Device>(weak_ptr)`, which throws `bad_weak_ptr` if any listed device expired, and dereferences a null selection when no device matches | OBSERVED; re-checked | crash | hard | S |
| PV-088 | ui-widgets | pv/widgets/devicetoolbutton.cpp (update_device_list) | Menu QActions are parented to the button and leak on every rebuild (leak) | OBSERVED | ui | hard | S |
| PV-089 | ui-widgets | pv/widgets/timestampspinbox.cpp:105-112 | Only a leading number is parsed and the rest ignored, so "1 ms" or "1e-3" become 1 s. On Qt 6 the unanchored match also accepts leading garbage that Qt 5 `exactMatch` rejects, so behaviour differs by Qt version | OBSERVED; gone (89858b4) | data | yes (offscreen widget) | S |
| PV-090 | ui-widgets | pv/widgets/sweeptimingwidget.cpp:88, :156 | Values from 0 to UINT64_MAX are held in a QDoubleSpinBox (MainBar's initial range): precision is lost above 2^53, and the cast back is UB at the top of the range | OBSERVED; re-checked | data | yes (offscreen widget) | M |
| PV-091 | ui-widgets | pv/widgets/sweeptimingwidget.cpp | Editable-list parse errors are ignored | OBSERVED | ui | hard | S |
| PV-092 | ui-widgets | pv/widgets/popup.cpp:260 | `QApplication::screenAt()` is dereferenced without a null check (anchor outside all screens); no outline is drawn when there is no room for the arrow | INFERRED / OBSERVED; re-checked | crash | hard | S |
| PV-093 | ui-widgets | pv/widgets/wellarray.cpp:236 | The brush array is never freed (leak) | OBSERVED; re-checked | ui | yes | S |
| PV-094 | ui-widgets | pv/widgets/colorbutton.cpp:77-87 | `set_palette` on a dialog-mode button dereferences a null `popup_` in release builds (only an assert guards it) | OBSERVED; re-checked | crash | yes (offscreen) | S |
| PV-095 | ui-widgets | pv/widgets/colorbutton.cpp:59, :106-111 | A programmatic `set_color` that matches a cell re-emits `selected` and closes the popup | OBSERVED | ui | hard | S |
| PV-096 | ui-widgets | pv/widgets/flowlayout.cpp:171, :201 | `item->widget()` is dereferenced unchecked for non-widget items, and const size queries change the parent's minimum height | OBSERVED; re-checked | crash | yes (offscreen layout with spacer) | S |
| PV-097 | ui-widgets | pv/widgets/flowlayout.*, pv/widgets/wellarray.* | Licence note: flowlayout is BSD (Qt examples) and wellarray is LGPL-2.1/GPL-3.0 (Qt), both distinct from PulseView's GPL-2.0-or-later | OBSERVED | cosmetic | n/a | S |
| PV-098 | build | CMake/GetGitRevisionDescription.cmake:42-49 | `get_git_head_revision` walks up to this repository's `.git`, so builds report 0.5.0-git-<hash of this repo's HEAD> | OBSERVED (effect INFERRED); re-checked | cosmetic | n/a | S |
| PV-099 | build | CMakeLists.txt:156-164 | The Qt 5 branch wins whenever Qt 5 Core is installed, so a Qt 6 build on a host that has both needs Qt 5 hidden (migration note) | OBSERVED; re-checked | cosmetic | n/a | S |
| PV-100 | build | test/CMakeLists.txt:228 | The test build duplicates the full application source list and references the never-set `pulseview_TEST_HEADERS_MOC` (harmless with AUTOMOC) | OBSERVED; re-checked | cosmetic | n/a | M |
| PV-101 | build | CMakeLists.txt:413 | `exprtk.hpp` is listed in `pulseview_HEADERS` (the QObject-derived/moc list) (harmless) | OBSERVED; re-checked | cosmetic | n/a | S |
| PV-102 | platform-packaging | contrib/pulseview_cross.nsi.in:165-166, :284-285 | The NSIS template hard-codes python34.dll/.zip, while the MXE build embeds CPython 3.13 | OBSERVED; re-checked | cosmetic | n/a | S |
| PV-103 | platform-packaging | 02_Tools/ (no makensis call) | No 02_Tools script runs makensis on `pulseview_cross.nsi`, although the MinGW image installs it (whether Windows delivery uses it is UNKNOWN) | OBSERVED | cosmetic | n/a | S |
| PV-104 | platform-packaging | android/ | The Android project targets SDK 14 with an Ant build that current SDKs no longer ship | INFERRED | cosmetic | n/a | L |
| PV-105 | resources | l10n/de.ts (305 msgs vs 399-405) | About 100 source strings have no German entry; ja_jp and zh_cn have 79 and 90 unfinished entries | OBSERVED; re-checked (counts) | cosmetic | n/a | M |
| PV-106 | resources | themes/ (dark style sheets) | The two dark theme style sheets (QDarkStyleSheet, DarkStyle) carry no licence headers; provenance UNKNOWN | OBSERVED | cosmetic | n/a | S |
| PV-107 | docs | NEWS, manual/, doc/pulseview.1 | Upstream docs are stale: NEWS ends at 0.4.0 (build reports 0.5.0), manual dated 2020-02-29, man page 2020-03-31, and the Mac OS X build chapter covers a platform not delivered | OBSERVED | cosmetic | n/a | S |

Merged duplicates: the packaging finding "NSIS Debug shortcut passes -l 5 and
crashes" is the same root cause as PV-001 and is folded into it. The two
`disconnect(signal_, SIGNAL(...))` sites (binary and tabular views) are one
row, PV-039. The math-signal finding (a) restates PV-021, and the decode-data
finding (c) is PV-028.

## Summary

The 16 findings give 107 rows: 19 gone, 1 not reproduced and 87 open.

Counts by Class x Testable headless (all 107 rows, gone ones included):

| Class | yes | hard | no | n/a | Total |
|---|---|---|---|---|---|
| crash | 17 | 5 | 1 | 0 | 23 |
| hang | 1 | 1 | 0 | 0 | 2 |
| race | 0 | 3 | 0 | 0 | 3 |
| data | 20 | 3 | 0 | 0 | 23 |
| ui | 8 | 29 | 1 | 0 | 38 |
| cosmetic | 1 | 3 | 0 | 14 | 18 |
| Total | 47 | 44 | 2 | 14 | 107 |

Open and headless-testable: 11 crash and 7 data. The open hang (PV-027) and
the three races (PV-009, PV-020, PV-034) are timing-dependent ("hard").

Gone before the pre-freeze fixes: PV-005 (MetadataValueNames comma), PV-015
(SignalBase::set_data disconnect), PV-018 (append after free_unused_memory),
PV-021 (sample() first-signal cache), PV-028 (resume_decode unowned unlock and
uninitialised decode_paused_). PV-020 is only partly fixed: eeb6779 fixed the
stop path, but data and segment-completed notifies can still be lost.

Gone in the pre-freeze fixes: PV-002, PV-006, PV-008, PV-010, PV-022, PV-026,
PV-029, PV-030, PV-040 and PV-042 (`94d4054`); PV-007, PV-011, PV-019 and PV-089
(`89858b4`, after their requirements were revised). PV-001 does not reproduce.
The two characterization tests that pinned PV-006 and PV-019 now assert the
fixed behavior.

Top 15 chosen for fixing before the baseline freeze, all done (PV-001 not
reproduced):

1. PV-007: StoreSession saves only segment 0, so every multi-segment .sr export is truncated (saved data); demo frames test.
2. PV-008: every analog channel is exported as VOLTAGE/VOLT (wrong saved metadata); headless store test.
3. PV-010: a failed save still reports success, which hides data loss; headless.
4. PV-022: uninitialised custom rate/count are written into every .pvs that has a math signal (nondeterministic saved session); headless.
5. PV-011: trigger times in segments >0 are offset (wrong trigger markers in multi-frame captures); demo soft trigger + frames.
6. PV-026: decoder logic outputs wider than 8 channels lose every byte but the first (wrong decoded data); headless with a test decoder.
7. PV-019: the analog range always includes 0, which shifts the "Signal average" threshold and the converted logic; the pinned test must flip before the freeze.
8. PV-006: metadata ids and positions diverge after a delete (wrong object or out_of_range, dangling observer pointers); the pinned test must flip before the freeze.
9. PV-040: tabular CSV export ends every line with a trailing comma (exported data format); offscreen.
10. PV-042: binary-decoder Save writes one byte more than is selected (exported data); offscreen QHexView.
11. PV-089: TimestampSpinBox reads "1 ms" as 1 s and behaves differently on Qt 5 and Qt 6, so it must be settled before a Qt-migration baseline; offscreen.
12. PV-001: `-l` dereferences a null context (crashes the CLI and the NSIS Debug shortcut); a one-line move after Context::create, testable by running offscreen.
13. PV-002: `--log-to-stdout` assigns a null optarg to std::string (crash/UB at start); one-line fix, testable by running offscreen.
14. PV-029: an off-by-one in `get_row_by_id` allows out-of-bounds row access; one-character fix with a unit test.
15. PV-030: the binary data lookups dereference a null class when it is absent (crash); small fix with a DecodeSignal test.

Next in line: PV-012 (restore_setup throws on a bad .pvs view index), PV-003
(theme index `at()` throws at start), PV-017 (out-of-bounds read in edge
search, ASan), PV-031 (init_pin_states out-of-bounds write), PV-013 (InputFile
stream pointer not initialised), PV-027 (inverted segment-completed notify;
hang, timing-dependent).
