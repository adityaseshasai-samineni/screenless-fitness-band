"""Run this after any change to docs/ too. Shrinks the pictures in cad/, the schematic sheets and the copper layers, for the web page in docs/. Run after render.py, air.py, standard.py and boards.py."""
import os
from PIL import Image
H = os.path.dirname(os.path.abspath(__file__)); O = os.path.join(H, "..", "docs", "img")
for n in ("air-finished", "air-finished-skin-side", "standard-finished", "standard-finished-skin-side", "both-finished"):
    i = Image.open(os.path.join(H, n + ".png")).convert("RGB"); i.thumbnail((1600, 1600), Image.LANCZOS); i.save(os.path.join(O, n + ".jpg"), quality=88, optimize=True, progressive=True)
for n in ("air-charging", "standard-charging", "air-exploded", "air-case-sizes", "air-board-battery-side", "air-board-skin-side", "standard-exploded", "standard-case-sizes", "standard-metal-parts", "standard-board-battery-side", "standard-board-skin-side"):
    i = Image.open(os.path.join(H, n + ".png")).convert("RGB"); i.thumbnail((900, 900), Image.LANCZOS); i.save(os.path.join(O, n + ".webp"), quality=84)
for n in ("air-charging", "standard-charging"):
    i = Image.open(os.path.join(H, n + ".png")).convert("RGB"); i.thumbnail((1600, 1600), Image.LANCZOS); i.save(os.path.join(O, n + ".jpg"), quality=88, optimize=True, progressive=True)
for b in ("air", "standard"):  # the schematics keep their full size and stay exact
    d = os.path.join(H, "..", b, "images", "schematic")
    for n in sorted(os.listdir(d)):
        if n.endswith(".png"): Image.open(os.path.join(d, n)).convert("RGB").save(os.path.join(O, f"schematic-{b}-{n[:-4]}.webp"), lossless=True, method=4)
    Image.open(os.path.join(H, "..", b, "images", "copper_layers.png")).convert("RGB").save(os.path.join(O, f"copper-{b}.webp"), lossless=True, method=4)
for f in os.listdir(O):
    if f.endswith("-cut.webp") and f != "air-finished-cut.webp": os.remove(os.path.join(O, f))
print(sorted(os.listdir(O)))
# a new address for each changed style or script file, so browsers never mix an old one with a new page
import hashlib, re
D = os.path.join(H, "..", "docs")
for f, user in (("band3d.js", "app.js"), ("app.js", "index.html"), ("style.css", "index.html")):
    v = hashlib.sha1(open(os.path.join(D, f), "rb").read()).hexdigest()[:8]; p = os.path.join(D, user); s = open(p).read()
    s, n = re.subn(re.escape(f) + r"(\?v=\w+)?(?=['\"])", f"{f}?v={v}", s); assert n == 1, (f, n); open(p, "w").write(s)
