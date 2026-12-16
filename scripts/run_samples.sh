#!/bin/sh
# Runs each stripped binary, PE under wine: the two builds must agree.
set -eu
cd "$(dirname "$0")/.."
export WINEDEBUG=-all

J='{"server":{"port":8443}}'
for s in c cpp rust; do
    case $s in
    c) set -- 1h30m 5 -3 12 7 ;;
    cpp) set -- "$J" 'a bb a c bb a' 3 4 -70 9 6 ;;
    rust) set -- "$J" '2*(3+4)-10/5' 'hello zword' ;;
    esac
    "bin/stripped/$s.elf" "$@" >"out/$s.elf.txt"
    wine "bin/stripped/$s.exe" "$@" 2>/dev/null | tr -d '\r' >"out/$s.exe.txt"
    cmp "out/$s.elf.txt" "out/$s.exe.txt" && echo "$s: ELF and PE agree"
    cat "out/$s.elf.txt"
done
