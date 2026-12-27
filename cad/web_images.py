"""Shrinks the pictures in cad/ for the web page in docs/. Run after render.py, air.py, standard.py and boards.py."""
import os
from PIL import Image
H = os.path.dirname(os.path.abspath(__file__)); O = os.path.join(H, "..", "docs", "img")
for n in ("air-finished", "air-finished-skin-side", "standard-finished", "standard-finished-skin-side", "both-finished"):
    i = Image.open(os.path.join(H, n + ".png")).convert("RGB"); i.thumbnail((1600, 1600), Image.LANCZOS); i.save(os.path.join(O, n + ".jpg"), quality=88, optimize=True, progressive=True)
for n in ("air-charging", "standard-charging", "air-exploded", "air-case-sizes", "air-board-battery-side", "air-board-skin-side", "standard-exploded", "standard-case-sizes", "standard-metal-parts", "standard-board-battery-side", "standard-board-skin-side"):
    i = Image.open(os.path.join(H, n + ".png")).convert("RGB"); i.thumbnail((900, 900), Image.LANCZOS); i.save(os.path.join(O, n + ".webp"), quality=84)
for n in ("air-charging", "standard-charging"):
    i = Image.open(os.path.join(H, n + ".png")).convert("RGB"); i.thumbnail((1600, 1600), Image.LANCZOS); i.save(os.path.join(O, n + ".jpg"), quality=88, optimize=True, progressive=True)
for f in os.listdir(O):
    if f.endswith("-cut.webp") and f != "air-finished-cut.webp": os.remove(os.path.join(O, f))
print(sorted(os.listdir(O)))
