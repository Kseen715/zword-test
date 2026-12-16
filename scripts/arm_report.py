"""Static comparison on ARM: discovery, partial share and goto counts.

ARM binaries are graded without running (no emulator here). Ground truth is
the unstripped symbols; a Thumb symbol carries its low bit set.
"""

import re

from load import ROOT, ghidra, run, zword

ARM = {
    "c.a64": "aarch64", "cpp.a64": "aarch64", "obf.a64": "aarch64",
    "c.a32": "arm32", "cpp.a32": "arm32", "obf.a32": "arm32",
}  # fmt: skip


def text_range(binary: str) -> range:
    listing = run("llvm-objdump-21", "-h", str(ROOT / "bin/full" / binary))
    row = re.search(r"\.text\s+(\w+)\s+(\w+)", listing)
    size, start = (int(v, 16) for v in row.groups())
    return range(start, start + size)


def symbols(binary: str) -> set[int]:
    path = str(ROOT / "bin/full" / binary)
    pattern = r"^\s*\d+: (\w+)\s+\S+ FUNC\s+\S+\s+\S+\s+\d+ (\S+)"
    pairs = re.findall(pattern, run("readelf", "-sW", path), re.M)
    inside = text_range(binary)
    # A Thumb function symbol has bit 0 set; the real start is one less.
    starts = {int(a, 16) & ~1 for a, name in pairs if ".cold" not in name}
    return {a for a in starts if a in inside}


print(f"{'binary':9} {'arch':8} {'tool':7} found   partial gotos")
for binary, arch in ARM.items():
    truth, inside = symbols(binary), text_range(binary)
    for tool in (ghidra, zword):
        found = tool(binary)
        starts = {a for a in found if a in inside}
        hits = len(truth & starts)
        partial = sum(found[a].status == "partial" for a in starts)
        gotos = sum(len(re.findall(r"\bgoto\b", found[a].code)) for a in starts)
        share = f"{hits}/{len(truth)} ({hits / len(truth):.0%})"
        print(
            f"{binary:9} {arch:8} {tool.__name__:7} {share:14} "
            f"{partial:3} {gotos:5}"
        )
