"""KiCad python: dump part positions of the routed board to board_parts.json (frame of gen/mech.py).
run: flatpak run --command=python3 org.kicad.KiCad board_dump.py"""
import pcbnew, json, os, math
H = os.path.dirname(os.path.abspath(__file__)); OX, OY = 130.0, 100.0
b = pcbnew.LoadBoard(os.path.join(H, '../../air/air.kicad_pcb')); t = pcbnew.ToMM
out = {}
for f in b.GetFootprints():
    p = f.GetPosition(); xs, ys = [], []
    for q in f.Pads():
        bb = q.GetBoundingBox(); xs += [t(bb.GetLeft()) - OX, t(bb.GetRight()) - OX]; ys += [OY - t(bb.GetTop()), OY - t(bb.GetBottom())]
    out[f.GetReference()] = dict(x=round(t(p.x) - OX, 3), y=round(OY - t(p.y), 3), rot=f.GetOrientationDegrees(), side='s' if f.IsFlipped() else 't',
        value=f.GetValue(), fp=str(f.GetFPID().GetLibItemName()), pads=[min(xs), max(xs), min(ys), max(ys)])
json.dump(out, open(os.path.join(H, 'board_parts.json'), 'w'), indent=1)
print(len(out))
