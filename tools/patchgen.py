#!/usr/bin/env python3

from sys import argv,exit
from ips import Patch


def main():
    if len(argv) < 3:
        print(f"Usage: {argv[0]} <original rom> <modified rom>")
        exit(1)
    with open(argv[1], 'rb') as original_file:
        original = bytearray(original_file.read())
        # blank out the unused code since it's often blanked in edits (0xc288..0xc529 + 0x10 iNES header)
        original[0xc298:0xc539] = [0xff] * (0xc529 - 0xc288)

    expansion = None
    with open(argv[2], 'rb') as changed_file:
        changed = changed_file.read()
        # The expansion banks sit between bank 2 and the fixed bank, which is followed by the 16 KB of CHR,
        # so the last 0x8000 bytes are the fixed bank and CHR whatever the expansion's size.
        if len(changed) > 0x14010:
            tail = len(changed) - 0x8000
            expansion = changed[0xc010:tail]
            changed = changed[:0xc010] + changed[tail:]

    p = Patch.create(original, changed)
    for r in p.records:
        if r.address >= 0x10:
            print("    vpatch(rom, 0x%05x, %4d," %
                    (r.address - 0x10, len(r.content)), end=" ")
        else:
            print("    pvpatch(&rom->header[0x%05x], %4d," %
                (r.address, len(r.content)), end=" ")
        for i,b in enumerate(r.content[:-1]):
            if not i % 12:
                print("\n       ", end="")
            print(" 0x%02x," % b, end="")
        print(" 0x%02x);" % r.content[-1])

    if expansion:
        empty = [0xff] * len(expansion)
        p = Patch.create(empty, expansion)
        for r in p.records:
            print("    pvpatch(&rom->expansion[0x%05x], %4d," %
                    (r.address, len(r.content)), end=" ")
            for i,b in enumerate(r.content[:-1]):
                if not i % 12:
                    print("\n       ", end="")
                print(" 0x%02x," % b, end="")
            print(" 0x%02x);" % r.content[-1])

if __name__ == "__main__":
    main()




