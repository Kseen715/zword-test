"""Readability and lost floating-point code over the functions both found."""

import re
from statistics import median

from load import BINARIES, ROOT, ghidra, is_cold, run, symbols, zword

# Scalar arithmetic only: moves and xor also serve integer code.
FLOAT_CODE = re.compile(r"\b(add|sub|mul|div|sqrt)s[sd]\b")
FLOAT_TEXT = re.compile(r"float|double|opaque|unknown")


def body(code: str) -> list[str]:
    code = re.sub(r"/\*.*?\*/", "", code, flags=re.S)
    lines = [line.strip() for line in code.splitlines()]
    return [x for x in lines if x and not x.startswith("//")]


def float_functions(binary: str) -> set[int]:
    path = str(ROOT / "bin/full" / binary)
    listing = run("objdump", "-d", "--no-show-raw-insn", path)
    parts = re.split(r"^([0-9a-f]+) <.*>:$", listing, flags=re.M)[1:]
    pairs = zip(parts[::2], parts[1::2], strict=True)
    return {int(a, 16) for a, code in pairs if FLOAT_CODE.search(code)}


for binary in BINARIES:
    g, z = ghidra(binary), zword(binary)
    real = {a for a, n in symbols(binary).items() if not is_cold(n)}
    both = [a for a in real if a in g and a in z]
    for name, found in (("ghidra", g), ("zword", z)):
        texts = ["\n".join(body(found[a].code)) for a in both]
        lines = [t.count("\n") + 1 for t in texts]
        gotos = sum(len(re.findall(r"\bgoto\b", t)) for t in texts)
        floats = [a for a in float_functions(binary) if a in both]
        lost = [a for a in floats if not FLOAT_TEXT.search(found[a].code)]
        flagged = sum(found[a].status == "partial" for a in lost)
        print(
            f"{binary:9} {name:7} functions {len(both)} lines {sum(lines)} "
            f"median {median(lines):.0f} gotos {gotos} float code "
            f"{len(floats)} lost {len(lost)} (marked partial {flagged})"
        )
