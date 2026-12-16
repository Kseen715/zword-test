"""zword on a Rust WebAssembly module. Ghidra 12.2 has no WASM processor,
so there is nothing to compare: this records what zword alone produces."""

import json
import subprocess

from load import ROOT

STORE = ROOT / "out/store/sample.wasm"
BINARY = ROOT / "bin/stripped/sample.wasm"
NAMES = {0: "classify", 1: "collatz_steps", 2: "fnv1a", 3: "gcd"}


def zword(*args: str) -> dict:
    out = subprocess.run(
        ["zword", *args, "--store", str(STORE)],
        capture_output=True, text=True,
    ).stdout  # fmt: skip
    return json.loads(out)


def all_lines(binary_id: str, index: int, artifact: str) -> list:
    lines, offset = [], 0
    while offset is not None:
        page = zword(
            "wasm-read-decompilation", binary_id, str(index), artifact,
            "--offset", str(offset), "--limit", "200",
        )  # fmt: skip
        lines += page["lines"]
        offset = page["next_offset"]
    return lines


binary_id = zword("import", str(BINARY))["binary_id"]
for index, name in NAMES.items():
    decompiled = zword("wasm-decompile", binary_id, str(index))
    artifact = decompiled["artifact_id"]
    print(f"=== {name} (index {index}) status {decompiled['status']}")
    for line in all_lines(binary_id, index, artifact):
        print("    " * line["indent"] + line["text"])
    print()
