"""Run the libsigrokdecode characterization tests: python3 run.py [MODULE ...] [-k SUBSTR]."""

import importlib
import sys
import time
import traceback
from pathlib import Path

HERE = Path(__file__).resolve().parent


def main(argv: list) -> int:
    sys.path.insert(0, str(HERE))
    sys.path.insert(1, str(HERE.parent))
    pattern = ''
    if '-k' in argv:
        i = argv.index('-k')
        pattern = argv[i + 1]
        argv = argv[:i] + argv[i + 2:]
    modules = argv or sorted(p.stem for p in HERE.glob('test_*.py'))
    passed, failed = 0, []
    for name in modules:
        mod = importlib.import_module(name)
        for fname in sorted(n for n in dir(mod) if n.startswith('test_')):
            label = f'{name}.py::{fname}'
            if pattern and pattern not in label:
                continue
            t0 = time.monotonic()
            try:
                getattr(mod, fname)()
            except Exception:
                failed.append(label)
                print(f'    FAIL  {label}\n{traceback.format_exc()}', flush=True)
                continue
            passed += 1
            print(f'    ok    {label} ({time.monotonic() - t0:.1f}s)', flush=True)
    print(f'\n==> {passed} passed, {len(failed)} failed')
    for label in failed:
        print(f'    failed: {label}')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
