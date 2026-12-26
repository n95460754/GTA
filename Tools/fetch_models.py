#!/usr/bin/env python3
"""Download CC0 photo-scanned 3D models from Poly Haven (https://polyhaven.com, license CC0) and convert
them from glTF into the engine's compact mesh format (Assets/Models/*.mesh + 512x512 albedo textures).

Mesh format "NGM1" (little endian):
  char[4] magic 'NGM1'; u32 submeshCount; f32 bmin[3]; f32 bmax[3]
  per submesh: char[64] texture file; u32 flags (1 = alpha cutout); u32 vertexCount; u32 indexCount;
               f32 vertices[vertexCount * 8] (pos.xyz, normal.xyz, uv.xy); u32 indices[indexCount]
Models are re-centred on X/Z with their lowest point at y = 0, in metres (glTF units).
Usage: python3 Tools/fetch_models.py
"""
import io, json, os, struct, urllib.request
import numpy as np

# engine mesh id order (keep in sync with Engine/Render/MeshIds.h)
MODELS = [
    "street_lamp_01", "metal_trash_can", "modular_street_seating", "fire_hydrant", "barrel_03", "trashbag",
    "planter_box_01", "fern_02", "outdoor_table_chair_set_01", "sofa_02",
    "coffee_table_round_01",
]
TEX = 512
UA = {"User-Agent": "ngow-model-fetch/1.0"}

def get(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=180) as r:
        return r.read()

COMP = {5126: (np.float32, 4), 5123: (np.uint16, 2), 5125: (np.uint32, 4), 5121: (np.uint8, 1), 5122: (np.int16, 2)}
NCOMP = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}

def accessor(gl, bins, idx):
    a = gl["accessors"][idx]
    bv = gl["bufferViews"][a["bufferView"]]
    dt, size = COMP[a["componentType"]]
    n = NCOMP[a["type"]]
    buf = bins[bv["buffer"]]
    off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
    stride = bv.get("byteStride", size * n)
    count = a["count"]
    if stride == size * n:
        arr = np.frombuffer(buf, dtype=dt, count=count * n, offset=off).reshape(count, n)
    else:
        arr = np.stack([np.frombuffer(buf, dtype=dt, count=n, offset=off + i * stride) for i in range(count)])
    arr = arr.astype(np.float32) if dt == np.float32 else arr
    if a.get("normalized") and dt != np.float32:
        arr = arr.astype(np.float32) / np.iinfo(dt).max
    return arr

def node_matrix(nd):
    if "matrix" in nd:
        return np.array(nd["matrix"], dtype=np.float64).reshape(4, 4).T
    T = np.eye(4); R = np.eye(4); S = np.eye(4)
    if "translation" in nd: T[:3, 3] = nd["translation"]
    if "rotation" in nd:
        x, y, z, w = nd["rotation"]
        R[:3, :3] = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
    if "scale" in nd: S = np.diag(list(nd["scale"]) + [1.0])
    return T @ R @ S

def convert(name, out_dir):
    from PIL import Image
    files = json.loads(get("https://api.polyhaven.com/files/" + name))
    g = files["gltf"]["1k"]["gltf"]
    gl = json.loads(get(g["url"]))
    inc = {k: v["url"] for k, v in g["include"].items()}
    bins = [get(inc[b["uri"]]) for b in gl["buffers"]]
    groups = {}  # material index -> list of (verts, idx)
    def visit(ni, parent):
        nd = gl["nodes"][ni]
        M = parent @ node_matrix(nd)
        if "mesh" in nd:
            Nm = np.linalg.inv(M[:3, :3]).T
            for prim in gl["meshes"][nd["mesh"]]["primitives"]:
                at = prim["attributes"]
                P = accessor(gl, bins, at["POSITION"]).astype(np.float64)
                N = accessor(gl, bins, at["NORMAL"]).astype(np.float64) if "NORMAL" in at else np.tile([0, 1, 0], (len(P), 1))
                UV = accessor(gl, bins, at["TEXCOORD_0"]) if "TEXCOORD_0" in at else np.zeros((len(P), 2), np.float32)
                I = accessor(gl, bins, prim["indices"]).reshape(-1).astype(np.uint32) if "indices" in prim else np.arange(len(P), dtype=np.uint32)
                P = (np.c_[P, np.ones(len(P))] @ M.T)[:, :3]
                N = N @ Nm.T
                N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
                V = np.c_[P, N, UV].astype(np.float32)
                groups.setdefault(prim.get("material", -1), []).append((V, I))
        for c in nd.get("children", []):
            visit(c, M)
    for ni in gl["scenes"][gl.get("scene", 0)]["nodes"]:
        visit(ni, np.eye(4))
    allP = np.concatenate([v[:, :3] for lst in groups.values() for v, _ in lst])
    lo, hi = allP.min(0), allP.max(0)
    shift = np.array([-(lo[0] + hi[0]) / 2, -lo[1], -(lo[2] + hi[2]) / 2], np.float32)
    subs = []
    for mi, lst in groups.items():
        verts, idx, base = [], [], 0
        for V, I in lst:
            V = V.copy(); V[:, :3] += shift
            verts.append(V); idx.append(I + base); base += len(V)
        V = np.concatenate(verts); I = np.concatenate(idx).astype(np.uint32)
        cutout = 0
        tex_name = f"{name}_{max(mi, 0)}.png"
        img = Image.new("RGBA", (TEX, TEX), (200, 200, 200, 255))
        if mi >= 0:
            mat = gl["materials"][mi]
            cutout = 1 if mat.get("alphaMode") in ("MASK", "BLEND") else 0
            pbr = mat.get("pbrMetallicRoughness", {})
            if "baseColorTexture" in pbr:
                src = gl["images"][gl["textures"][pbr["baseColorTexture"]["index"]]["source"]]["uri"]
                img = Image.open(io.BytesIO(get(inc[src]))).convert("RGBA").resize((TEX, TEX), Image.LANCZOS)
            f = pbr.get("baseColorFactor")
            if f and "baseColorTexture" not in pbr:
                img = Image.new("RGBA", (TEX, TEX), tuple(int(255 * c ** (1 / 2.2)) for c in f[:3]) + (255,))
        img.save(os.path.join(out_dir, tex_name), optimize=True)
        subs.append((tex_name, cutout, V, I))
    blo = lo + shift; bhi = hi + shift
    with open(os.path.join(out_dir, name + ".mesh"), "wb") as fo:
        fo.write(b"NGM1"); fo.write(struct.pack("<I", len(subs)))
        fo.write(struct.pack("<6f", *blo, *bhi))
        for tex_name, cutout, V, I in subs:
            fo.write(tex_name.encode().ljust(64, b"\0")[:64])
            fo.write(struct.pack("<III", cutout, len(V), len(I)))
            fo.write(V.astype("<f4").tobytes()); fo.write(I.astype("<u4").tobytes())
    tris = sum(len(s[3]) for s in subs) // 3
    print(f"{name}: {len(subs)} submeshes, {tris} triangles, size {np.round(bhi - blo, 2)} m")
    return tris, bhi - blo

def main():
    out_dir = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Assets", "Models")
    os.makedirs(out_dir, exist_ok=True)
    lines = ["# Model credits", "", "All models are from Poly Haven (https://polyhaven.com) under **CC0 1.0 (public domain)**,",
             "converted by `Tools/fetch_models.py` (textures resized to 512x512).", "",
             "| Model | Triangles | Size (m) | Page |", "|---|---|---|---|"]
    for name in MODELS:
        tris, size = convert(name, out_dir)
        lines.append(f"| {name} | {tris} | {size[0]:.2f} x {size[1]:.2f} x {size[2]:.2f} | https://polyhaven.com/a/{name} |")
    with open(os.path.join(out_dir, "CREDITS.md"), "w") as f:
        f.write("\n".join(lines) + "\n")

if __name__ == "__main__":
    main()
