#!/bin/bash
# Runs the small validation traces in tests/ and prints each run's summary.
# Usage (from the repo root):  ./tests/run_tests.sh
# Each test makes a config from cfgs_lab3/cfg_rob32_ipc2.xml with its own ROB / LSQ / IPC values.
BASE=cfgs_lab3/cfg_rob32_ipc2.xml
OUT=tests/results.txt
mkdir -p tests/cfgs
: > "$OUT"
run() {   # run <name> <trace dir> <ROB> <LSQ> <IPC>
  cfg=tests/cfgs/cfg_$1.xml
  sed -e "s/ROBSize=\"[0-9]*\"/ROBSize=\"$3\"/" -e "s/LSQSize=\"[0-9]*\"/LSQSize=\"$4\"/" \
      -e "s/IPC=\"[0-9]*\"/IPC=\"$5\"/" "$BASE" > "$cfg"
  echo "=== $1  (trace=$2 ROB=$3 LSQ=$4 IPC=$5) ===" | tee -a "$OUT"
  ./waf --run "scratch/MultiCoreSimulator --CfgFile=$cfg --BMsPath=tests/$2 --LogFileGenEnable=0" 2>&1 \
    | grep -E "Simulation End|retired=" | tee -a "$OUT"
}
run T1a_compute_ipc1  t1_compute      64 8 1
run T1b_compute_ipc4  t1_compute      64 8 4
run T2_rob_full       t2_robfull      16 8 4
run T3_loads_only     t3_loads        32 8 4
run T4_stores_only    t4_stores       32 2 4
run T5_store_to_load  t5_fwd          32 8 4
run T6_lsb_full       t6_lsbfull      32 2 4
run T7a_ooo_commit    t7_ooo          16 8 4
run T7b_ooo_control   t7_ooo_control  16 8 4
echo "Saved to $OUT"
