<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-bindings-swig

Paths below are relative to `05_Software/libsigrok/` unless they start with
`02_Tools/` or `05_Software/`.

## Routing

- Signals: SWIG `.i` files, Python `sigrok.core` / `_classes`, `setup.py`,
  PyGObject, numpy arrays from packets, Ruby module `sigrok`, Java package
  `org.sigrok.core.classes`, `LogCallback`, `DatafeedCallback`,
  `sigrok-core.jar`, `doc.py`, `--enable-python|ruby|java`.
- First entry point: `bindings/swig/classes.i` (shared by all languages), then
  the language file `bindings/python/sigrok/core/classes.i`,
  `bindings/ruby/classes.i` or `bindings/java/org/sigrok/core/classes/classes.i`.
- Focused tests: none in `tests/`.
- Look-alikes elsewhere: the wrapped C++ API and the `enums.i` generator ->
  `libsigrok-bindings-cxx`; configure gating and Makefile rules ->
  `libsigrok-build-packaging`; the embedded Python decoder API belongs to
  libsigrokdecode, not here.

## Purpose and boundaries

Generates Python, Ruby and Java bindings from the libsigrokcxx header with SWIG
and owns their type maps, callback adapters and language idioms; every call
forwards to libsigrokcxx. No PulseView, sigrok-cli or project delivery uses
these bindings: the project staging scripts copy only libraries, binaries and
decoders (`02_Tools/build/build_linux.sh:208-215`,
`02_Tools/build/build_appimage.sh:147-157`), and the Windows builder installs
no SWIG.

## Public interface

- Shared layer (`bindings/swig/classes.i`): `std::shared_ptr` wrappers for every
  libsigrokcxx class, the whole header plus the generated `bindings/swig/enums.i`,
  attribute properties for Python and Ruby (getters only for Java), and
  container templates in `bindings/swig/templates.i` (string, driver, format,
  channel-group, option, variant and config maps; device, channel, option,
  variant, flag and trigger vectors).
- Python: package `sigrok.core` re-exports SWIG module `classes`; extension
  `sigrok.core._classes` built by `setup.py` with `swig -c++ -threads`.
  - Returned `Glib::VariantBase` values become native Python objects through
    PyGObject `GLib.Variant.unpack()`.
  - `Configurable.config_set(key, value)` and `Driver.scan(**kwargs)` convert
    by the key's data type; `InputFormat.create_input(**kw)` and
    `OutputFormat.create_output(dev, **kw)` convert by the option's default type.
  - Any Python callable can be a log, datafeed or session-stopped callback.
  - `Packet.payload` returns Header, Meta, Logic or Analog; `Logic.data` is a
    `uint8` array (samples x unit size), `Analog.data` a `float32` array
    (channels x samples).
  - Enum classes support hashing, comparison and printing; map properties
    return `dict`.
- Ruby: module `sigrok`; variants convert recursively to Ruby values; Ruby
  `Proc` objects serve as callbacks; `Analog#data` returns nested arrays.
- Java: package `org.sigrok.core.classes`; JNI library
  `sigrok_java_core_classes`; `Glib::VariantBase` is an opaque `Variant`;
  vectors map to `java.util.Vector` and string-keyed maps to `java.util.Map`;
  `Context.add_log_callback(LogCallback)` and
  `Session.add_datafeed_callback(DatafeedCallback)`.
- `Glib::DateTime` has no type map in any language.
- Docs: `doc.py <python|ruby|java> <index.xml> [start|end]` turns libsigrokcxx
  Doxygen XML into SWIG documentation directives; `bindings/python/Doxyfile`
  and `bindings/java/Doxyfile` produce HTML API docs.

## Invariants

- `sigrok::Error` becomes the language's memory error for `SR_ERR_MALLOC`, value
  error for `SR_ERR_ARG` and runtime error otherwise, with the message
  (`bindings/swig/classes.i:27-47`).
- Python callbacks run with the GIL held; an exception or a non-None return is
  printed and reported to C++ as `sigrok::Error(SR_ERR)`; callables are kept
  alive with a reference.
- Wrapped C++ calls release the GIL (`-threads`, `bindings/python/setup.py:74`).
- Logic and analog arrays wrap the payload buffer without copying.
- Ruby callback procs are registered with the GC for the life of the C++
  callback; Java callbacks hold global references and attach a detached native
  thread for the call.
- Every binding consumes the generated `bindings/swig/enums.i` and compiles
  with the configured glibmm flags (`configure.ac:682-683`).
- A binding is built only when the C++ bindings and its own prerequisites are
  present; `make distcheck` always disables Python (`Makefile.am:25-26`).

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Expose a new libsigrokcxx class or accessor | shared-pointer list and attributes in `bindings/swig/classes.i`; containers in `templates.i` | build each enabled binding; import smoke |
| Python value conversion | variant typemaps and kwargs helpers in the Python `classes.i` | demo `config_get`/`config_set` round trip |
| Python callbacks or GIL | callback typemaps in the Python `classes.i`; `setup.py` | demo session with raising callbacks |
| numpy payloads | `Logic`/`Analog` extensions in the Python `classes.i` | dtype and shape in a demo capture |
| Ruby conversions or callbacks | `bindings/ruby/classes.i` | `ruby -e 'require "sigrok"'` demo |
| Java containers or callbacks | Java `classes.i`, `interfaces/*.java` | demo program with `-Xcheck:jni` |
| glibmm-2.68 migration | `Variant<T>::create`, `Glib::ustring`, `VARIANT_TYPE_*`, `cast_dynamic` in all three `classes.i`; C++ standard flags reaching the SWIG build (`Makefile.am:980`, `1047`, `1115`) | build every binding against glibmm-2.68 only |
| Python 3.12+ migration | `setup.py` (distutils import), `setup.py build_ext/install` calls in `Makefile.am`, `PyInt_*` uses, numpy headers | build and import on Python 3.12/3.13 |
| SWIG, Ruby 3 or JDK upgrade | version checks in `configure.ac`; SWIG workarounds in `templates.i`, `swig/classes.i`; Ruby `ANYARGS` casts | regenerate wrappers; compare warnings |

## Key behaviors

- `REQ-FUNC-e1fdcbbb` — the Python bindings import as `sigrok.core`.
- `REQ-REL-0b631d2b` — `sigrok::Error` maps to language exceptions.
- `REQ-DATA-15c74a32` — returned variants become native Python objects.
- `REQ-DATA-1e46d59e` — Python values converted by the key's data type.
- `REQ-REL-22be3dc8` — Python callbacks run under the GIL; failures report `SR_ERR`.
- `REQ-DATA-dc25b8f0` — logic and analog payloads as numpy arrays.
- `REQ-FUNC-1f3be4a9` — Java callback interfaces invoked from native threads.
- `REQ-FUNC-3bf6e89b` — binding docs generated from the C++ Doxygen XML.
- Binding gating in configure is `REQ-PLAT-a10f7823` (libsigrok-build-packaging).
- Ruby conversions and callbacks, Java containers, enum extras, input/output
  option kwargs (no req).

## Files

- `bindings/swig/classes.i` — shared SWIG layer: exceptions, shared pointers, attributes, header include.
- `bindings/swig/templates.i` — STL container template instantiations.
- `bindings/swig/doc.py` — Doxygen XML to per-language SWIG documentation directives.
- `bindings/python/setup.py` — setuptools build of `sigrok.core._classes`.
- `bindings/python/sigrok/__init__.py` — package marker.
- `bindings/python/sigrok/core/__init__.py` — re-exports `classes`.
- `bindings/python/sigrok/core/classes.i` — Python type maps, callbacks, numpy, kwargs.
- `bindings/python/Doxyfile` — Python API HTML docs.
- `bindings/ruby/classes.i` — Ruby module, conversions, Proc callbacks.
- `bindings/java/org/sigrok/core/classes/classes.i` — Java module, containers, JNI callbacks.
- `bindings/java/org/sigrok/core/interfaces/DatafeedCallback.java` — datafeed callback interface.
- `bindings/java/org/sigrok/core/interfaces/LogCallback.java` — log callback interface.
- `bindings/java/Doxyfile` — Java API HTML docs.
- Generated at build time, not in Git: `bindings/swig/enums.i`, Python
  `doc_start.i`/`doc_end.i`, Ruby and Java `doc.i` and wrapper sources,
  `sigrok-core.jar`, the JNI library.
