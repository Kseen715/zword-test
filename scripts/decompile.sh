#!/bin/sh
# Decompiles every function of every stripped binary with both tools.
set -eu
cd "$(dirname "$0")/.."
root=$PWD
rm -rf out/ghidra out/zword out/project out/store
mkdir -p out/ghidra out/zword out/project out/store

for bin in bin/stripped/*; do
    name=${bin##*/}
    # wasm has its own zword commands and no Ghidra processor: handled apart.
    case $name in *.wasm) continue ;; esac

    /usr/bin/time -v -o "out/zword/$name.time" \
        zword sweep-export "$bin" --store "out/store/$name" \
        --output "out/zword/$name.tsv" >"out/zword/$name.log" 2>&1

    /usr/bin/time -v -o "out/ghidra/$name.time" \
        ghidra.analyzeHeadless "$root/out/project" "p_$name" \
        -import "$root/$bin" -scriptPath "$root/scripts" \
        -postScript ExportC.java "$root/out/ghidra/$name.jsonl" \
        -deleteProject >"out/ghidra/$name.log" 2>&1
    echo "$name done"
done
