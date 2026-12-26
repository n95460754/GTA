#!/usr/bin/env python3
"""Download CC0 photo-scanned PBR textures from Poly Haven (https://polyhaven.com, license CC0)
and convert them to the engine's layer files in Assets/Textures/.

Each layer gets <layer>_albedo.jpg, <layer>_normal.jpg (OpenGL convention) and <layer>_rough.jpg.
Run once; the results are committed so players never need internet access.
Usage: python3 Tools/fetch_textures.py [--size 1024]
"""
import io, json, os, sys, urllib.request

# engine layer name -> Poly Haven asset id (order = texture array layer index, keep in sync with
# Engine/Render/TextureLayers.h)
LAYERS = [
    ("asphalt",   "asphalt_02"),
    ("paving",    "rectangular_paving"),
    ("sand",      "sand_01"),
    ("grass",     "leafy_grass"),
    ("stucco",    "white_stucco"),
    ("facade",    "concrete_tile_facade"),
    ("brick",     "painted_brick"),
    ("bark",      "bark_brown_02"),
    ("metal",     "metal_plate"),
    ("concrete",  "brushed_concrete"),
    ("plaster",   "grey_plaster"),
    ("rooftiles", "clay_roof_tiles"),
]
MAPS = [("albedo", "Diffuse"), ("normal", "nor_gl"), ("rough", "Rough")]

def get(url):
    req = urllib.request.Request(url, headers={"User-Agent": "ngow-texture-fetch/1.0"})
    with urllib.request.urlopen(req, timeout=120) as r:
        return r.read()

def main():
    from PIL import Image
    size = 1024
    if "--size" in sys.argv:
        size = int(sys.argv[sys.argv.index("--size") + 1])
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Assets", "Textures")
    os.makedirs(root, exist_ok=True)
    credits = ["# Texture credits", "",
               "All textures below are from Poly Haven (https://polyhaven.com) and are released under",
               "**CC0 1.0 (public domain)**. They were resized and re-encoded by `Tools/fetch_textures.py`.", "",
               "| Engine layer | Poly Haven asset | Page |", "|---|---|---|"]
    for layer, asset in LAYERS:
        files = json.loads(get("https://api.polyhaven.com/files/" + asset))
        for suffix, key in MAPS:
            entry = files[key]["1k"]
            fmt = "jpg" if "jpg" in entry else "png"
            data = get(entry[fmt]["url"])
            img = Image.open(io.BytesIO(data))
            img = img.convert("L" if suffix == "rough" else "RGB").resize((size, size), Image.LANCZOS)
            out = os.path.join(root, f"{layer}_{suffix}.jpg")
            img.save(out, quality=88 if suffix != "normal" else 92)
            print("wrote", out)
        credits.append(f"| {layer} | {asset} | https://polyhaven.com/a/{asset} |")
    with open(os.path.join(root, "CREDITS.md"), "w") as f:
        f.write("\n".join(credits) + "\n")

if __name__ == "__main__":
    main()
