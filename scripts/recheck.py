"""Recompiles each tool's C and runs it against the original machine code.

The text is never repaired by hand: the edits below are mechanical, the same
for every function, and only turn a tool's notation into valid C.
"""

import os
import re
import subprocess
import sys

from load import BINARIES, ROOT, TARGETS, ghidra, symbols, zword

OUT = ROOT / "out/recheck"
RECHECK = ROOT / "recheck"
MINGW = "x86_64-w64-mingw32-gcc"
STACK_LOCAL = (
    r"^ +((?!return)\w+ \**)"
    r"((?:local|[a-z]+Stack)_([0-9a-f]+))( \[\d+\])?;\n"
)
LINKED = ("crc32c_update", "mz_compress2")
# The PE's fprintf and its stream getter carry no useful symbol.
PE_FPRINTF, PE_IOB = "140012c70", "14001a110"
SKIPPED = {
    "json_port", "top_word", "config_port", "digest_hex", "obf_decode",
}  # fmt: skip
DOUBLE_RESULT = {"variance", "total_area"}
NO_RESULT = {"sort_items", "encode_all", "expr_eval"}
C_FLAGS = ['-O0', '-std=gnu17', '-w', '-fwrapv', '-fno-strict-aliasing',
           '-Wno-int-conversion', '-Wno-incompatible-pointer-types',
           '-Wno-incompatible-function-pointer-types',
           '-Wno-implicit-function-declaration']  # fmt: skip


def on_frame(code: str) -> str:
    """Puts stack locals at the offsets that their names state."""
    macros = []

    def place(match: re.Match) -> str:
        kind, name, offset, array = match.groups()
        at = f"(frame + FRAME_TOP - 0x{offset})"
        value = f"(({kind}*){at})" if array else f"(*({kind}*){at})"
        macros.append(f"#define {name} {value}")
        return ""

    code = re.sub(STACK_LOCAL, place, code, flags=re.M)
    if not macros:
        return code
    code = code.replace("\n{\n", "\n{\n  uint8_t frame[FRAME_TOP + 64];\n", 1)
    return "\n".join(macros) + "\n" + code


def plain_ghidra(code: str) -> str:
    code = re.sub(r"^\s*long in_FS_OFFSET;\n", "", code, flags=re.M)
    code = re.sub(r"^.*(std::|__cxa_).*\n", "", code, flags=re.M)
    code = re.sub(r"\(undefined1\s+\[16\]\)", "(u128)", code)
    code = re.sub(r"undefined1 (\w+) \[16\];", r"u128 \1;", code)
    code = re.sub(r"undefined1 (\w+) \[13\];", r"undefined13 \1;", code)
    code = re.sub(r"(\w+)\._8_8_ = (.+);", r"SET_HIGH8(\1, \2);", code)
    code = re.sub(r"(\w+)\._0_8_ = (.+);", r"SET_LOW8(\1, \2);", code)
    return on_frame(code)


def plain_zword(code: str) -> str:
    return code.split("// landing pad 0x")[0]


def callee(name: str, own: int, names: dict[int, str]) -> str:
    address = name.rsplit("_", 1)[1]
    if int(address, 16) == own:
        return "decompiled"
    if address.lstrip("0") == PE_FPRINTF:
        return "fprintf"
    symbol = names.get(int(address, 16))
    return symbol if symbol in LINKED else "unexpected_call"


def prelude(code: str, own: int, names: dict[int, str]) -> str:
    functions = set(re.findall(r"\b(?:thunk_FUN|FUN|sub)_[0-9a-f]+\b", code))
    runtime = set(re.findall(r"\b(?:__cxa|_ZNS|_ZTI)\w+", code))
    data = set(re.findall(r"\b(?:g|unknown\w*|PTR\w*)_[0-9a-f]{6,}\b", code))

    lines = [f"#define {f} {callee(f, own, names)}" for f in functions]
    lines += [f"#define {f} unexpected_call" for f in runtime]
    lines += [f"static uint64_t {d};" for d in data]
    for d in data:
        if d.endswith(PE_IOB):
            lines += ['__attribute__((constructor)) static void init(void)',
                      f'{{ {d} = (uint64_t)__acrt_iob_func; }}']  # fmt: skip
    return "\n".join(lines) + "\n"


def lost_result(name: str, code: str) -> bool:
    return name not in NO_RESULT and bool(
        re.search(r"^void (sub|FUN)_", code, re.M)
    )


def hides_address(code: str) -> bool:
    """A data address printed as a string: compiled, it would move."""
    return bool(re.search(r'\("[^"]*" \+', code))


def attempt(*command) -> str:
    done = subprocess.run(
        [str(c) for c in command], capture_output=True, text=True, cwd=OUT
    )
    return "" if done.returncode == 0 else done.stderr or "failed"


def build(binary: str, name: str, tool, code: str, address: int) -> str:
    if hides_address(code):
        return "not run: an address is printed as a string literal"
    pe = binary.endswith(".exe")
    stem = f"{binary}.{name}.{tool.__name__}"
    names = symbols(binary)
    plain = {"ghidra": plain_ghidra, "zword": plain_zword}[tool.__name__]
    text = plain(code)
    header = f'#include "shim_{tool.__name__}.h"\n'
    (OUT / f"{stem}.c").write_text(
        header + prelude(text, address, names) + text
    )

    target = ["--target=x86_64-w64-mingw32"] if pe else []
    error = attempt('clang', *target, *C_FLAGS, '-I', RECHECK, '-c',
                    f'{stem}.c', '-o', f'{stem}.o')  # fmt: skip
    if error:
        return "no compile: " + re.search(r"error: (.*)", error)[1]

    bits = tool is zword and name in DOUBLE_RESULT
    void = lost_result(name, text)
    compiler = MINGW if pe else "gcc"
    place = ["-static", "-Wl,--image-base=0x7000000000"] if pe else ["-pie"]
    error = attempt(
        compiler, '-O1', '-w', '-fwrapv', *(['-fPIE'] if not pe else []),
        f'-DTEST=test_{name}', f'-DREF={address:#x}',
        *(['-DBITS'] if bits else []),
        *(['-DLOST_RESULT'] if void else []), '-I', ROOT / 'vendor/miniz',
        '-I', RECHECK, RECHECK / 'harness.c', RECHECK / 'image.c',
        ROOT / 'vendor/miniz/miniz.c', f'{stem}.o', *place, '-lm',
        '-o', f'{stem}.run',
    )  # fmt: skip
    return "no link: " + error.strip()[-200:] if error else ""


def execute(binary: str, name: str, tool, tries: int = 3) -> str:
    runner = ["wine"] if binary.endswith(".exe") else []
    command = [*runner, f"./{binary}.{name}.{tool.__name__}.run"]
    environment = {**os.environ, "WINEDEBUG": "-all"}
    try:
        done = subprocess.run(
            [*command, str(ROOT / 'bin/stripped' / binary)],
            capture_output=True, text=True, cwd=OUT, timeout=40,
            env=environment,
        )  # fmt: skip
    except subprocess.TimeoutExpired:
        # wine itself stalls at times: only a repeated timeout is a result.
        return execute(binary, name, tool, tries - 1) if tries else "timeout"
    return done.stdout.strip() or f"died, exit {done.returncode}"


OUT.mkdir(parents=True, exist_ok=True)
only = sys.argv[1:]
for binary in BINARIES:
    where = {name: a for a, name in symbols(binary).items()}
    for name in TARGETS[binary.split(".")[0]]:
        if name in SKIPPED or (only and name not in only):
            continue
        for tool in (ghidra, zword):
            found = tool(binary)[where[name]]
            failure = build(binary, name, tool, found.code, where[name])
            result = failure or execute(binary, name, tool)
            if lost_result(name, found.code):
                result += ", the text returns nothing"
            print(
                f"{binary:9} {name:15} {tool.__name__:7} {result}", flush=True
            )
