#!/bin/sh
# The offline gravity harness (src/tools/gravity_test.cpp): the Watchman decode, the calibration parse, the ingest
# seam and the recorded-capture replayer, over the banked fixtures (docs/fixtures.md; fixture paths via
# QLHS_HID_BIN / QLHS_LH_CONFIG_DIR). Without fixtures it skips, with clear lines for what to re-bank.
set -e
cd "$(dirname "$0")/.."
mkdir -p build
c++ -O1 src/tools/gravity_test.cpp src/driver/gravity.cpp src/driver/sync.cpp src/driver/net.cpp \
  -Isrc -ldl -pthread -o build/test_gravity
build/test_gravity
