"""Saves a hash of the C sources the wasm was built from, so a test can tell when site/dwrandomizer.wasm is stale.

Run it right after rebuilding the wasm: python tools/wasm_stamp.py
The hash covers common/*.c, common/*.h and CMakeLists.txt with line endings ignored (a Windows checkout and CI see the
same text). It is written to site/dwrandomizer.src.sha256 and compared by tests/archipelago/test_release_lint.py.
"""
import glob
import hashlib
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "site", "dwrandomizer.src.sha256")


def source_hash():
    names = sorted(glob.glob(os.path.join(ROOT, "common", "*.c")) + glob.glob(os.path.join(ROOT, "common", "*.h"))) + [os.path.join(ROOT, "CMakeLists.txt")]
    h = hashlib.sha256()
    for name in names:
        with open(name, "rb") as f:
            data = f.read().replace(b"\r\n", b"\n")
        h.update(os.path.relpath(name, ROOT).replace("\\", "/").encode() + b"\0" + data + b"\0")
    return h.hexdigest()


def main():
    with open(OUT, "w", newline="\n") as f:
        f.write(source_hash() + "\n")
    print("wrote " + os.path.relpath(OUT, ROOT))


if __name__ == "__main__":
    main()
