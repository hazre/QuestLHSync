#!/bin/sh
# Station steadiness: an outlier is absorbed, a repeated one moves the frame (driver's relations.cpp semantics,
# ported into src/xr/steadiness.h). Builds the tester with the host compiler (the flake dev shell's).
set -e
cd "$(dirname "$0")/.."
mkdir -p build
c++ -O1 src/tools/steadiness_test.cpp -Isrc -o build/test_steadiness
build/test_steadiness
