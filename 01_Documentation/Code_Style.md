# Code style

Only the rules no tool checks. `bash -n` and `py_compile` catch syntax, the tests in
`02_Tools/test/` check behavior (`bash 02_Tools/test/run_tests.sh`), and the upstream trees bring
their own style. Write code that an agent can read in as few lines as possible.

## All code

- Simple, direct code; no speculative abstraction, wrapper layers or options nobody uses.
- One responsibility per file. Split a file that grows past about 400 lines, so a reader opens only
  what it needs. Existing upstream files are exempt.
- Explicit names over comments. A comment says why, never what; no commented-out code.
- No file banners, license headers, section markers or end-of-file markers in first-party files
  (`AGENTS.md`, "Code style and license"). Existing markers and Doxygen docstrings in `02_Tools`
  stay until the file is reworked; new code does not add them.
- Fail closed at trust boundaries (USB replies, capture files, lock files, manifests, downloads,
  program output): validate, report a clear error and stop; never guess or continue with partial
  data.
- Never write calibration, flash or EEPROM on an instrument. The protocol references in
  `04_HardwareDocu/<device>/` say which opcodes are safe; leave the others alone.
- English for identifiers, comments, log messages and test names. Text files use LF; only `*.ps1`,
  `*.bat` and `*.cmd` use CRLF (`.gitattributes`).

## Upstream trees (`05_Software/`)

- Code inside an upstream tree follows that tree's style: the Linux kernel style for libsigrok,
  libsigrokdecode and PulseView C/C++ (each tree's `HACKING`), PEP 8 with single quotes and no
  double blank lines for decoders.
- Keep the diff against upstream as small as the change allows, so the tree can still be compared
  and rebased against its pinned commit (`02_Tools/upstream/upstreams.lock.toml`).
- A new driver lives in `libsigrok/src/hardware/<name>/` with `api.c`, `protocol.c` and
  `protocol.h`, like every other driver.

## Shell (`02_Tools/`)

- Bash only. An entry-point script starts with `set -euo pipefail`; a sourced helper does not.
- Scripts are run as `bash <script>`, never through the executable bit, and never assume a working
  directory: they find the repository from `${BASH_SOURCE[0]}`.
- A test is `02_Tools/test/<name>_test.sh` or `*_smoke.sh`, exits 0 on pass, 77 when it cannot run
  on this host, anything else on failure. A test that verifies a requirement names its
  `REQ-...` id in its first comment line.

## Python

- Standard library in `02_Tools`; a script with dependencies declares them in its project's
  `pyproject.toml` and runs with `uv run` (`protocol_probe`).
- PEP 8, type hints on functions, one-line module docstring.
- Write files with `newline="\n"`.

## PowerShell

- Only for entry points that run on the Windows host (`check_host.ps1`, `run_tests.ps1`,
  `build_delivery_set.ps1`); build and packaging logic stays in Bash and runs in WSL or a builder.
