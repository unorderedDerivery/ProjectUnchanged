# Downloads the CC0 photo textures the game uses from Poly Haven (https://polyhaven.com, CC0, no attribution required).
# Writes Tools/art/textures/<id>/<id>_{diff,nor_dx,arm}_<res>.jpg and checks each file's md5.
# Run with any Python 3:  python Tools/art/fetch_textures.py

import hashlib
import json
import os
import urllib.request

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "textures")
AGENT = {"User-Agent": "ProjectUnchanged-asset-fetch"}

# id -> resolution; walls and floor fill the screen, props are small
TEXTURES = {
    "plastered_wall_04": "2k",     # corridor walls above the band, ceilings
    "peeling_painted_wall": "2k",  # the dark painted band below 105cm
    "dirty_tiles": "2k",           # every floor
    "rusty_painted_metal": "1k",   # flat doors and painted metal parts
    "metal_plate_02": "1k",        # elevator steel and aluminium
    "fine_grained_wood": "1k",     # counter and desk
    "green_metal_rust": "1k",      # mailboxes and the filing cabinet
}
MAPS = {"Diffuse": "diff", "nor_dx": "nor_dx", "arm": "arm"}


def get_json(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers=AGENT), timeout=30) as r:
        return json.load(r)


credits = []
for asset, res in TEXTURES.items():
    files = get_json("https://api.polyhaven.com/files/" + asset)
    info = get_json("https://api.polyhaven.com/info/" + asset)
    folder = os.path.join(HERE, asset)
    os.makedirs(folder, exist_ok=True)
    for key, short in MAPS.items():
        entry = files[key][res]["jpg"]
        path = os.path.join(folder, "%s_%s_%s.jpg" % (asset, short, res))
        if os.path.exists(path) and hashlib.md5(open(path, "rb").read()).hexdigest() == entry["md5"]:
            continue
        with urllib.request.urlopen(urllib.request.Request(entry["url"], headers=AGENT), timeout=120) as r:
            data = r.read()
        if hashlib.md5(data).hexdigest() != entry["md5"]:
            raise RuntimeError("md5 mismatch for " + entry["url"])
        open(path, "wb").write(data)
        print("got", os.path.basename(path), len(data) // 1024, "KB")
    width_mm = info.get("dimensions", [2000, 2000])[0]
    credits.append("| %s | %s | %.0f cm | %s |" % (asset, res, width_mm / 10.0, ", ".join(info.get("authors", {}).keys())))

with open(os.path.join(HERE, "CREDITS.md"), "w", encoding="utf-8") as f:
    f.write("# 텍스처 출처\n\n모두 Poly Haven(https://polyhaven.com)의 CC0 텍스처다. 출처 표기 의무는 없지만 기록해 둔다.\n\n")
    f.write("| 에셋 | 해상도 | 실제 폭 | 작가 |\n|---|---|---|---|\n")
    f.write("\n".join(credits) + "\n")
print("done", len(credits))
