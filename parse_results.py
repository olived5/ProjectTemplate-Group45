#!/usr/bin/env python3
"""Parse logs/robX_ipcY.log -> results.csv + plots (PNG). Usage: python3 parse_results.py [log_dir] [label]"""
import re, sys, glob, os, csv
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt

log_dir = sys.argv[1] if len(sys.argv) > 1 else "logs"
label = sys.argv[2] if len(sys.argv) > 2 else "gemm"
rows = []
for f in sorted(glob.glob(os.path.join(log_dir, label + "_rob*_ipc*.log"))):
    m = re.search(r"rob(\d+)_ipc(\d+)", f)
    rob, ipc = int(m.group(1)), int(m.group(2))
    txt = open(f).read()
    end = {int(c): int(n) for c, n in re.findall(r"Cpu (\d+) Simulation End @ processor cycle # (\d+)", txt)}
    st = re.findall(r"Cpu (\d+) retired=(\d+) IPC=([\d.]+) loads=(\d+) stores=(\d+) fwdLoads=(\d+) "
                    r"robFullStallCycles=(\d+) lsqFullStallCycles=(\d+)", txt)
    bus = re.search(r"Current Simulation Done at Bus Clock Cycle # (\d+)", txt)
    if not end or not st:
        print("WARNING: incomplete log", f); continue
    retired = sum(int(s[1]) for s in st)
    rows.append(dict(rob=rob, ipc=ipc,
        cycles=max(end.values()),                       # slowest core = execution time
        avg_core_ipc=sum(float(s[2]) for s in st)/len(st),
        retired=retired,
        fwd_loads=sum(int(s[5]) for s in st),
        rob_stalls=sum(int(s[6]) for s in st),
        lsq_stalls=sum(int(s[7]) for s in st),
        bus_cycles=int(bus.group(1)) if bus else ""))
if not rows: sys.exit("no logs parsed")
with open(f"results_{label}.csv", "w", newline="") as fh:
    w = csv.DictWriter(fh, fieldnames=rows[0].keys()); w.writeheader(); w.writerows(rows)

def plot(key, ylabel, fname, title):
    plt.figure(figsize=(6, 4))
    for ipc in sorted({r["ipc"] for r in rows}):
        pts = sorted((r["rob"], r[key]) for r in rows if r["ipc"] == ipc)
        plt.plot([p[0] for p in pts], [p[1] for p in pts], marker="o", label=f"IPC={ipc}")
    plt.xscale("log", base=2); plt.xticks(sorted({r["rob"] for r in rows}), sorted({r["rob"] for r in rows}))
    plt.xlabel("ROB size (entries)"); plt.ylabel(ylabel); plt.title(f"{title} [{label}]")
    plt.grid(True, alpha=.3); plt.legend(); plt.tight_layout(); plt.savefig(fname, dpi=200); plt.close()

plot("cycles", "Execution time (CPU cycles, slowest core)", f"plot_{label}_cycles.png", "Execution time vs ROB size (LSQ=8)")
plot("avg_core_ipc", "Average per-core IPC", f"plot_{label}_ipc.png", "Achieved IPC vs ROB size (LSQ=8)")
plot("rob_stalls", "ROB-full stall cycles (all cores)", f"plot_{label}_rob_stalls.png", "ROB-full stalls vs ROB size")
plot("lsq_stalls", "LSQ-full stall cycles (all cores)", f"plot_{label}_lsq_stalls.png", "LSQ-full stalls vs ROB size")
print(open(f"results_{label}.csv").read())
