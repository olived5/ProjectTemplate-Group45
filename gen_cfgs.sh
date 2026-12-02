#!/bin/bash
# Usage: ./gen_cfgs.sh <base_config.xml> <out_dir>
# Creates cfg_rob{16,32,64}_ipc{1,2,4}.xml (LSQ=8) from a base config by adding
# ROBSize / LSQSize / IPC attributes to the root <MCoreSimProject> element.
BASE=$1
OUT=$2
mkdir -p "$OUT"
for rob in 16 32 64; do
  for ipc in 1 2 4; do
    perl -0pe "s/<MCoreSimProject(\s)/<MCoreSimProject ROBSize=\"$rob\" LSQSize=\"8\" IPC=\"$ipc\"\$1/" "$BASE" > "$OUT/cfg_rob${rob}_ipc${ipc}.xml"
  done
done
grep -c "ROBSize" "$OUT"/*.xml | head -3
