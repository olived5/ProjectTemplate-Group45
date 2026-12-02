#!/bin/bash
# Usage (from the ns-3 root):  ./run_sweep.sh <cfg_dir> <BMsPath> <label>
# Example: ./run_sweep.sh cfgs BM_gemm gemm
# Only the summary lines are kept in logs/<label>_rob<R>_ipc<I>.log; the millions of debug lines are discarded
# (printing or saving them is very slow and can fill the disk)
CFG_DIR=$1
BMS=$2
LABEL=$3
mkdir -p logs
./waf configure
for rob in 16 32 64; do
  for ipc in 1 2 4; do
    name=rob${rob}_ipc${ipc}
    echo "=== ${LABEL} $name ($(date +%H:%M:%S)) ==="
    ./waf --run "scratch/MultiCoreSimulator --CfgFile=${CFG_DIR}/cfg_${name}.xml --BMsPath=${BMS} --LogFileGenEnable=0" 2>&1 | grep -E "Simulation End|retired=|Current Simulation Done|PROGRESS" > logs/${LABEL}_${name}.log
    grep -E "Simulation End|retired=" logs/${LABEL}_${name}.log
  done
done
