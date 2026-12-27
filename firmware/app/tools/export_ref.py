"""Export held-out recordings + the Python (hr2.py) per-window reference outputs.
Run:  PYTHONDONTWRITEBYTECODE=1 ../band-algo/.venv/bin/python -B tools/export_ref.py
Read-only use of band-algo (imports its src/, reads its data cache)."""
import sys, os
BA = "../band-algo"
sys.path.insert(0, BA + "/src")
sys.dont_write_bytecode = True
import numpy as np
import data, hr2, evaluate as ev

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data")
cfg = hr2.Cfg2()

def nlms2_causal(x, acc, taps=16, mu=0.07, use_mag=False):
    """hr2.nlms2 with the |a| mean replaced by the causal running mean (cap 4096 samples) that the
    firmware uses; hr2.py subtracts the whole-recording mean, which a streaming device cannot know."""
    m = np.sqrt((acc ** 2).sum(0)); mm = np.empty(len(m)); mean = 0.0; c = 0
    for i in range(len(m)):
        c = min(c + 1, 4096); mean += (m[i] - mean) / c; mm[i] = m[i] - mean
    ax = np.vstack([acc, mm]); na = 4; n = len(x)
    pad = np.concatenate([np.zeros((na, taps - 1)), ax], axis=1); w = np.zeros(na * taps); out = np.empty(n)
    for i in range(n):
        u = pad[:, i:i + taps].ravel(); e = x[i] - w @ u; w += mu * e * u / (u @ u + 1e-3); out[i] = e
    return out

_orig_nlms2 = hr2.nlms2

def dump(name, ppg_names, ppg, acc, ref=None):
    n = len(ppg[0])
    cols = np.column_stack(list(ppg) + list(acc))
    hdr = ",".join(ppg_names + ["ax", "ay", "az"])
    np.savetxt(f"{OUT}/{name}_in.csv", cols, delimiter=",", header=hdr, comments="", fmt="%.7g")
    r = np.full(0, np.nan) if ref is None else ref
    for tag, fn in (("py", _orig_nlms2), ("pycausal", nlms2_causal)):
        hr2.nlms2 = fn
        o = hr2.run_stream2({k: v for k, v in zip(ppg_names, ppg)}, np.asarray(acc), cfg)
        hrs = np.array([w["hr"] for w in o]); cf = np.array([hr2.window_conf(w, cfg) for w in o])
        rr = np.full(len(o), np.nan); rr[:min(len(o), len(r))] = r[:len(o)]
        np.savetxt(f"{OUT}/{name}_{tag}.csv", np.column_stack([hrs, cf, rr]), delimiter=",", header="hr,conf,ref", comments="", fmt="%.6f")
        print(name, tag, "MAE vs ref", np.nanmean(np.abs(hrs - rr)))

d = {r.name: r for r in data.load_dalia()}
r = d["dalia_S4"]                       # held-out, Fitzpatrick IV: first 12 min (sitting -> stairs -> table soccer)
n = 12 * 60 * 32
nw = (n - 256) // 64 + 1
dump("dalia_S4", ["green"], [r.ppg["green"][:n]], r.acc[:, :n], r.ref)
s = {x.name: x for x in data.load_spc()}["spc_TEST_15"]   # held-out SPC treadmill, 2 green channels
dump("spc_TEST_15", ["green1", "green2"], [s.ppg["green1"], s.ppg["green2"]], s.acc, s.ref)

# firmware demo stream: S4 minutes 9.5 .. 14.5 (end of sitting -> transient -> stairs), 1 channel, float32
a, b = int(9.5 * 60 * 32), int(14.5 * 60 * 32)
np.savetxt(f"{OUT}/fw_stream_in.csv", np.column_stack([r.ppg["green"][a:b], r.acc[:, a:b].T]), delimiter=",",
           header="green,ax,ay,az", comments="", fmt="%.7g")
ref = r.ref[a // 64:b // 64]   # ref is per 2 s window (64 samples)
np.savetxt(f"{OUT}/fw_stream_ref.csv", ref, fmt="%.2f")
print("fw stream", b - a, "samples")
