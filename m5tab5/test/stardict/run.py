#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""0057: main/stardict.c and dmeta.c over dictionaries made here.

    make -C test/stardict run

Writes small StarDict dictionaries to a temporary folder, in each shape the
reader takes -- a plain .dict, dictzip's of one member and of two, 64-bit
offsets, a .syn and a .syn.dz, files out of order -- and has ./lookup read
every definition and look words up. Then ones it must refuse, by its reason.
"""

import gzip
import os
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
CHUNK = 1000

# "wordNNN" for bulk, so definitions cross dictzip's chunks.
WORDS = {f"word{i:03d}": f"Filler {i}. " + "abcdefghij" * (i % 40 + 1) for i in range(200)}
WORDS.update({
    "Apple": "A fruit.",
    "cat": "A small animal that says meow.",
    "catalog": "A list. " + "long " * 700 + "the end",
    "definitely": "Without doubt.",
    "phonetic": "Of the sounds of speech.",
})
SYNONYMS = {"feline": "cat", "kitty": "cat", "surely": "definitely"}


def member(data, chunk=CHUNK):
    """One dictzip member: gzip, each chunk flushed whole, sizes in RA."""
    z = zlib.compressobj(9, zlib.DEFLATED, -15)
    parts = [z.compress(data[i:i + chunk]) + z.flush(zlib.Z_FULL_FLUSH)
             for i in range(0, len(data), chunk)]
    ra = struct.pack("<HHH", 1, chunk, len(parts)) + b"".join(struct.pack("<H", len(p)) for p in parts)
    extra = b"RA" + struct.pack("<H", len(ra)) + ra
    return (b"\x1f\x8b\x08\x04" + bytes(6) + struct.pack("<H", len(extra)) + extra +
            b"".join(parts) + z.flush() + struct.pack("<II", zlib.crc32(data), len(data)))


def write(folder, name, dz=0, bits=32, syn=None, shuffled=False):
    """The dictionary; returns its .ifo and the .dict's bytes."""
    order = sorted(WORDS, key=lambda w: (w.lower(), w))
    if shuffled:
        order.reverse()
    idx, body = b"", b""
    for w in order:
        text = WORDS[w].encode()
        idx += w.encode() + b"\0" + struct.pack(">QI" if bits == 64 else ">II", len(body), len(text))
        body += text
    base = os.path.join(folder, name)
    ifo = ["StarDict's dict ifo file", "version=3.0.0", f"bookname={name}", f"wordcount={len(order)}",
           f"idxfilesize={len(idx)}", f"idxoffsetbits={bits}", "sametypesequence=m"]
    put(base + ".idx", idx)
    if syn:
        rows = b"".join(s.encode() + b"\0" + struct.pack(">I", order.index(SYNONYMS[s])) for s in sorted(SYNONYMS))
        ifo.append(f"synwordcount={len(SYNONYMS)}")
        put(base + syn, gzip.compress(rows) if syn.endswith(".dz") else rows)
    if dz == 0:
        put(base + ".dict", body)
    elif dz == 1:
        put(base + ".dict.dz", member(body))
    else:
        cut = len(body) // CHUNK // 2 * CHUNK
        put(base + ".dict.dz", member(body[:cut]) + member(body[cut:]))
    put(base + ".ifo", "\n".join(ifo).encode() + b"\n")
    return base + ".ifo", body


def put(path, data):
    with open(path, "wb") as f:
        f.write(data)


def lookup(*args):
    p = subprocess.run([os.path.join(HERE, "lookup"), *args], capture_output=True, text=True, timeout=60)
    return p.returncode, p.stdout + p.stderr


def main():
    checks = failed = 0

    def expect(what, got, status, *texts):
        nonlocal checks, failed
        checks += 1
        code, out = got
        missing = [t for t in texts if t not in out]
        if code != status or missing:
            failed += 1
            print(f"FAIL: {what}: exit {code}, wanted {status}; not there: {missing}\n{out}")

    with tempfile.TemporaryDirectory() as tmp:
        size = sum(len(t) for t in WORDS.values())
        for name, options in {
            "plain": {},
            "plain-syn": {"syn": ".syn"},
            "dictzip": {"dz": 1, "syn": ".syn.dz"},
            "two-members": {"dz": 2, "syn": ".syn"},
            "offsets-64": {"bits": 64, "dz": 1},
            "out-of-order": {"shuffled": True, "syn": ".syn"},
        }.items():
            ifo, _ = write(tmp, name, **options)
            expect(name + ", whole", lookup(ifo), 0,
                   f"{name}: {len(WORDS)} words, {len(SYNONYMS) if 'syn' in options else 0} synonyms",
                   f"read all {len(WORDS)} definitions, {size} bytes", "rows in order",
                   *(["sorted at open"] if options.get("shuffled") else []))
            expect(name + ", words", lookup(ifo, "cat", "word199", "apple", "~fonetik", "~definately"), 0,
                   "[cat] [catalog]", WORDS["cat"], WORDS["word199"][:200], "[Apple]", "[phonetic]", "[definitely]")
            if "syn" in options:
                expect(name + ", a synonym", lookup(ifo, "feline"), 0, "[feline -> cat]", WORDS["cat"])

        ifo, body = write(tmp, "cut", dz=1)
        whole = member(body)
        put(ifo[:-4] + ".dict.dz", whole[:len(whole) * 3 // 4])
        expect("a .dict.dz cut short", lookup(ifo), 1, "cut short")
        put(ifo[:-4] + ".dict.dz", gzip.compress(body))
        expect("gzip, not dictzip", lookup(ifo), 1, "not dictzip")
        ifo, _ = write(tmp, "short")
        with open(ifo[:-4] + ".idx", "r+b") as f:
            f.truncate(100)
        expect("an .idx cut short", lookup(ifo), 1, "shorter than the .ifo says")
        put(ifo, b"something else\n")
        expect("no .ifo", lookup(ifo), 1, "not a StarDict .ifo")

    print(f"stardict: {checks - failed} of {checks} checks passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
