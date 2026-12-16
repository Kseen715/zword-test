"""Writes COMPARISON.html: real code, Ghidra and zword side by side."""

import re
from html import escape

from load import BINARIES, ROOT, TARGETS, ghidra, symbols, zword

SOURCES = {
    "c": "samples/c/main.c",
    "cpp": "samples/cpp/main.cpp",
    "rust": "samples/rust/src/main.rs",
    "obf": "samples/obf/main.c",
}
STYLE = """
:root { color-scheme: light dark; }
body { font: 15px/1.5 system-ui, sans-serif; margin: 1.5rem; }
nav a { margin-right: .8rem; white-space: nowrap; }
table { border-collapse: collapse; width: 100%; table-layout: fixed; }
th, td { border: 1px solid #8886; padding: .5rem; vertical-align: top; }
th { text-align: left; }
th:first-child { width: 26%; }
pre { font-size: 12px; line-height: 1.4; margin: 0; overflow: auto;
      max-height: 40rem; }
"""


def source(language: str, name: str) -> str:
    lines = (ROOT / SOURCES[language]).read_text().splitlines()
    definition = re.compile(rf"\b{name}\(")
    start = next(
        i for i, line in enumerate(lines)
        if definition.search(line) and not line.startswith((' ', '//'))
    )  # fmt: skip
    end = lines.index("}", start)
    return "\n".join(lines[start : end + 1])


def verdicts() -> dict[tuple[str, str, str], str]:
    """Each result row starts with binary, name and tool; skip stray lines."""
    found = {}
    for row in (ROOT / "out/recheck.txt").read_text().splitlines():
        fields = row.split(maxsplit=3)
        if len(fields) == 4 and fields[2] in ("ghidra", "zword"):
            found[tuple(fields[:3])] = fields[3]
    return found


def cell(binary: str, name: str, tool, address: int, checked: dict) -> str:
    found = tool(binary)[address]
    result = checked.get((binary, name, tool.__name__), "compared by reading")
    note = f"<p>Status: {found.status}. Run: {escape(result)}</p>"
    return f"<td>{note}<pre>{escape(found.code.strip())}</pre></td>"


def section(binary: str, name: str, checked: dict) -> str:
    language = binary.split(".")[0]
    address = next(a for a, n in symbols(binary).items() if n == name)
    real = escape(source(language, name))
    cells = [cell(binary, name, t, address, checked) for t in (ghidra, zword)]
    return (
        f'<h2 id="{binary}-{name}">{name}, {binary}, {address:#x}</h2>'
        "<table><tr><th>Real code</th><th>Ghidra 12.2</th>"
        f"<th>zword 0.2.3</th></tr><tr><td><pre>{real}</pre></td>"
        f"{''.join(cells)}</tr></table>"
    )


checked = verdicts()
pairs = [(b, n) for b in BINARIES for n in TARGETS[b.split(".")[0]]]
links = "".join(f'<a href="#{b}-{n}">{b} {n}</a> ' for b, n in pairs)
sections = "\n".join(section(b, n, checked) for b, n in pairs)
(ROOT / "COMPARISON.html").write_text(
    '<!DOCTYPE html><html lang="en"><meta charset="utf-8">'
    "<title>Real code, Ghidra, zword</title>"
    f"<style>{STYLE}</style><h1>Real code, Ghidra, zword</h1>"
    '<p>Stripped -O2 binaries. "Run" is the recompiled text against the '
    f"original machine code.</p><nav>{links}</nav>{sections}</html>\n"
)
