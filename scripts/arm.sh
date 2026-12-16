#!/bin/sh
# Builds the C, C++ and obfuscated samples for AArch64 and ARM32 with zig
# (installed). No run: these are graded statically only.
set -eu
cd "$(dirname "$0")/.."
mkdir -p bin/full bin/stripped

C="-O2 -I vendor/miniz samples/c/main.c vendor/miniz/miniz.c"
CXX="-O2 -std=c++20 -I vendor/json samples/cpp/main.cpp"
OBF="-O2 samples/obf/main.c"

build() {
    target=$1 tag=$2
    zig cc -target "$target" $C -o "bin/full/c.$tag"
    zig c++ -target "$target" $CXX -o "bin/full/cpp.$tag"
    zig cc -target "$target" $OBF -o "bin/full/obf.$tag"
}

build aarch64-linux-gnu a64
build arm-linux-gnueabihf.2.31 a32

for tag in a64 a32; do
    for f in bin/full/*.$tag; do
        llvm-strip-21 --strip-all -o "bin/stripped/${f##*/}" "$f"
    done
done
