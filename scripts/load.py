"""Both tools' output and the true function starts, keyed by address."""

import base64
import json
import re
import subprocess
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BINARIES = [
    "c.elf", "c.exe", "cpp.elf", "cpp.exe", "rust.elf", "rust.exe",
    "obf.elf", "obf.exe",
]  # fmt: skip
TOOLS = ["ghidra", "zword"]
TARGETS = {
    'c': [
        'crc32c_update', 'parse_duration', 'vm_run', 'table_put',
        'sort_items', 'variance', 'pack_record',
    ],
    'cpp': [
        'total_area', 'ring_push', 'ring_drain', 'json_port', 'top_word',
        'weighted_sum',
    ],
    'rust': [
        'expr_eval', 'fletcher32', 'collatz_peak', 'month_days',
        'encode_all', 'config_port', 'digest_hex',
    ],
    'obf': ['obf_checksum', 'obf_classify', 'obf_decode'],
}  # fmt: skip


@dataclass
class Decompiled:
    status: str
    code: str


def run(*command: str) -> str:
    return subprocess.run(
        command, check=True, capture_output=True, text=True
    ).stdout


def ghidra(binary: str) -> dict[int, Decompiled]:
    lines = (ROOT / f"out/ghidra/{binary}.jsonl").read_text().splitlines()
    rows = map(json.loads, lines)
    return {r["address"]: Decompiled(r["status"], r["c"] or "") for r in rows}


def zword(binary: str) -> dict[int, Decompiled]:
    found = {}
    for line in (ROOT / f"out/zword/{binary}.tsv").read_text().splitlines():
        address, status, code = line.split("\t")[:3]
        text = base64.b64decode(code).decode()
        found[int(address, 16)] = Decompiled(status, text)
    return found


def text_range(binary: str) -> range:
    listing = run("objdump", "-h", str(ROOT / "bin/full" / binary))
    row = re.search(r"^\s*\d+ \.text\s+(\w+)\s+(\w+)", listing, re.M)
    size, start = (int(v, 16) for v in row.groups())
    return range(start, start + size)


def symbols(binary: str) -> dict[int, str]:
    """Function symbols of .text; a `.cold` part is not a function."""
    path = str(ROOT / "bin/full" / binary)
    if binary.endswith(".elf"):
        pattern = r"^\s*\d+: (\w+)\s+\S+ FUNC\s+\S+\s+\S+\s+\d+ (\S+)"
        pairs = re.findall(pattern, run("readelf", "-sW", path), re.M)
        base = 0
    else:
        pattern = r"\(sec\s+1\).*\(ty\s+20\).* 0x(\w+) (\S+)$"
        pairs = re.findall(pattern, run("objdump", "-t", path), re.M)
        base = text_range(binary).start

    inside = text_range(binary)
    starts = {base + int(a, 16): name for a, name in pairs}
    return {a: n for a, n in starts.items() if a in inside}


def is_cold(name: str) -> bool:
    return ".cold" in name
