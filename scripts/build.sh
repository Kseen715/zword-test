#!/bin/sh
# Builds every sample as ELF and PE from source: bin/full has the symbols
# (ground truth), bin/stripped is what both decompilers read.
set -eu
cd "$(dirname "$0")/.."

MINIZ=https://github.com/richgel999/miniz/releases/download/3.1.2
JSON=https://github.com/nlohmann/json/releases/download/v3.12.0
PE_CC=x86_64-w64-mingw32-gcc
PE_CXX=x86_64-w64-mingw32-g++
PE_RUST=x86_64-pc-windows-gnu
ELF_RUST=x86_64-unknown-linux-gnu

mkdir -p vendor/miniz vendor/json bin/full bin/stripped
[ -f vendor/miniz/miniz.c ] || {
    curl -sSfL -o vendor/miniz.zip "$MINIZ/miniz-3.1.2.zip"
    unzip -qo vendor/miniz.zip -d vendor/miniz
}
[ -f vendor/json/json.hpp ] ||
    curl -sSfL -o vendor/json/json.hpp "$JSON/json.hpp"

C="-O2 -std=gnu17 -I vendor/miniz samples/c/main.c vendor/miniz/miniz.c"
CXX="-O2 -std=c++20 -I vendor/json samples/cpp/main.cpp"
OBF="-O2 -std=gnu17 samples/obf/main.c"
gcc $C -no-pie -o bin/full/c.elf
$PE_CC $C -static -o bin/full/c.exe
g++ $CXX -no-pie -o bin/full/cpp.elf
$PE_CXX $CXX -static -o bin/full/cpp.exe
gcc $OBF -no-pie -o bin/full/obf.elf
$PE_CC $OBF -static -o bin/full/obf.exe

(cd samples/rust && cargo build -q --release --target $ELF_RUST &&
    cargo build -q --release --target $PE_RUST)
cp samples/rust/target/$ELF_RUST/release/sample-rust bin/full/rust.elf
cp samples/rust/target/$PE_RUST/release/sample-rust.exe bin/full/rust.exe

for f in bin/full/*.elf; do strip -o "bin/stripped/${f##*/}" "$f"; done
for f in bin/full/*.exe; do
    x86_64-w64-mingw32-strip -o "bin/stripped/${f##*/}" "$f"
done
