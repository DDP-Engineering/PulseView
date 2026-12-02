<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-properties

## Routing

Pick this page for: device option editors (capture ratio, frame limit,
timebase, volts/div, voltage threshold, probe factor, averaging, coupling,
trigger source/slope, ...), import/export option dialogs' editors, the
`pv::prop` property types (`Bool`, `Double`, `Enum`, `Int`, `String`), the
`pv::binding` classes (`Binding`, `binding::Device`,
`binding::InputOutput`), and `Glib::VariantBase` marshalling between
libsigrokcxx and Qt widgets.

Start at `05_Software/pulseview/pv/binding/device.cpp` for device keys or
`pv/binding/inputoutput.cpp` for module options; widget behaviour is in
`pv/prop/*.cpp`. No automated test covers this component.

Nearby: decoder option binding (`pv/binding/decoder.*`) is
`pulseview-decode-data`; the popups and dialogs that host these forms are
`pulseview-ui-dialogs` (`popups/deviceoptions`, `dialogs/inputoutputoptions`);
the sample rate editor is the toolbar in `pulseview-ui-dialogs`.

## Purpose and boundaries

Translates libsigrok configuration keys and module options, which are typed
`Glib::VariantBase` values, into Qt editor widgets and back. A `Property`
holds a getter, a setter, a name and a description and creates one widget on
demand; a `Binding` owns a list of properties and lays them out in a
`QFormLayout`. This is the main glibmm surface of PulseView: every value
passes through `Glib::VariantBase`, `Glib::Variant<T>` or raw `GVariant`.

## Public interface

- `pv::prop::Property` - `name`, `desc`, `get_widget(parent, auto_commit)`,
  `labeled_widget`, `update_widget`, `commit`; `Getter`/`Setter` are
  `std::function` over `Glib::VariantBase`.
- `Bool`, `Double(decimals, suffix, range, step)`,
  `Enum(values: vector<pair<VariantBase, QString>>)`,
  `Int(suffix, range, special_value_text)`, `String`.
- `pv::binding::Binding` - `properties`, `commit`, `add_properties_to_form`,
  `get_property_form`, `update_property_widgets`, static `print_gvariant`.
- `pv::binding::Device(shared_ptr<sigrok::Configurable>)` - signal
  `config_changed`.
- `pv::binding::InputOutput(map<string, shared_ptr<sigrok::Option>>)` -
  `options()` returns the edited option map for `create_input` /
  `create_output`.

## Invariants

- A property creates its widget once; later `get_widget` calls return the
  same widget (Enum returns the cached slider or combo box).
- A property whose getter throws `sigrok::Error` or returns an empty variant
  has no widget.
- `Int` commits a value of the same GVariant type it last read; its editor
  range never exceeds the platform `int` range.
- `binding::Device` getters and setters capture the configurable by
  reference to the binding; the binding must outlive its widgets.
- Sample rate is never bound here.

## Key behaviors

- `REQ-FUNC-122c90c4` - editor per supported device key.
- `REQ-FUNC-7a0bab2d` - keys without GET and SET are skipped.
- `REQ-UX-bf6b39cd` - engineering-unit labels for listed values.
- `REQ-FUNC-73e2aeea` - commit writes to the device and emits
  `config_changed`.
- `REQ-FUNC-bcde2608` - input/output module option editors.
- `REQ-UX-4b4ef992` - evenly spaced numeric choices as a slider.
- `REQ-FUNC-d1a76833` - integer values keep their variant type.
- `REQ-REL-a84ce6e9` - unreadable value means no editor.
- `REQ-UX-00eef4e8` - form layout, help toggle, auto-commit.

## Files

- `05_Software/pulseview/pv/prop/property.cpp`, `property.hpp` - abstract
  property.
- `05_Software/pulseview/pv/prop/bool.cpp`, `bool.hpp` - check box.
- `05_Software/pulseview/pv/prop/double.cpp`, `double.hpp` - double spin box.
- `05_Software/pulseview/pv/prop/enum.cpp`, `enum.hpp` - combo box or slider.
- `05_Software/pulseview/pv/prop/int.cpp`, `int.hpp` - integer spin box over
  all GVariant integer types.
- `05_Software/pulseview/pv/prop/string.cpp`, `string.hpp` - line edit.
- `05_Software/pulseview/pv/binding/binding.cpp`, `binding.hpp` - property
  list and form layout.
- `05_Software/pulseview/pv/binding/device.cpp`, `device.hpp` - device
  configuration keys.
- `05_Software/pulseview/pv/binding/inputoutput.cpp`, `inputoutput.hpp` -
  input/output module options.
