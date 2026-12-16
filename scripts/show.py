"""Prints one function as both tools decompiled it: show.py c.elf vm_run"""

import sys

from load import ghidra, symbols, zword

binary, name = sys.argv[1:]
address = next(a for a, n in symbols(binary).items() if n == name)
for tool in (ghidra, zword):
    found = tool(binary).get(address)
    print(f"=== {tool.__name__} {binary} {name} {address:#x}")
    print(f"[{found.status}]\n{found.code}" if found else "[not found]")
