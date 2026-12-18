#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
: "${CV32E40P_DIR:?Set CV32E40P_DIR to the CV32E40P RTL checkout}"
export DESIGN_RTL_DIR="$(cd "$CV32E40P_DIR/rtl" && pwd)"
mkdir -p build
verilator --cc --exe --build -j 4 -Wno-fatal -Wno-BLKANDNBLK --top-module cv32e40p_top -GCOREV_PULP=1 \
    --Mdir "$PWD/build/obj" -f "$DESIGN_RTL_DIR/../cv32e40p_manifest.flist" "$PWD/sim.cpp"
