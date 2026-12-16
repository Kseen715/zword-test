"""Function discovery on stripped binaries against the real symbols."""

import re

from load import BINARIES, ghidra, is_cold, symbols, text_range, zword


def score(found: dict, truth: dict[int, str], inside: range) -> str:
    real = {a for a, name in truth.items() if not is_cold(name)}
    starts = {a for a in found if a in inside}
    extra = starts - set(truth)

    hits = len(real & starts)
    partial = sum(found[a].status == "partial" for a in starts)
    failed = sum(found[a].status == "failed" for a in starts)
    gotos = sum(len(re.findall(r"\bgoto\b", found[a].code)) for a in starts)
    return (
        f"{hits}/{len(real)} ({hits / len(real):.0%}) extra {len(extra)} "
        f"partial {partial} failed {failed} gotos {gotos}"
    )


for binary in BINARIES:
    truth, inside = symbols(binary), text_range(binary)
    for tool in (ghidra, zword):
        print(binary, tool.__name__, score(tool(binary), truth, inside))
