#!/usr/bin/env python3
"""ULTRAKILL's environment gibs - the bits a hard landing knocks out of the floor (SceneHelper.CreateEnviroGibs: its
FootstepSet's enviroGibs) - out of the player's own copy into UltraSam's small model files (D-002: never into git or a
release; drawn by the plugin, Feel/Chunks.cpp).

    <ukvenv>\\Scripts\\python.exe -I tools/convert_chunks.py [--game "<ULTRAKILL folder>"] [--out assets_build/Mods/UltraSam/Models]

Each prefab EnvironmentChunk, 2, 3 (stone) and EnvironmentChunkWood, 2, 3 (wood): the mesh on its root, the root's scale
baked in -> ChunkStone1..3.usmd, ChunkWood1..3.usmd. Their material (Wall) is replaced in the game by the hit floor's
own, as ULTRAKILL does; its main texture -> Chunk.tga, the stand-in where the floor's can't be had. And a broken
cannonball's bits, StoneChunk1..4 (its BreakChunks) -> ChunkBreak1..4.usmd, centred, in their own Wall: Chunk.tga.

In the coin's format (tools/convert_coin.py): "USMD", version 1, the texture's 64-byte file name, vertices (position in
ULTRAKILL's units, Sam's axes - z flipped; normal; uv), indices (uint32, triangles, winding turned for the flipped z).
"""
import argparse
import struct
import sys
from pathlib import Path

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"
BUNDLES = ("gameprefabs_assets_all.bundle", "assets_assets_assets/models.bundle", "assets_assets_assets/textures.bundle",
           "assets_assets_assets/materials.bundle")
CHUNKS = {"EnvironmentChunk": "ChunkStone1", "EnvironmentChunk2": "ChunkStone2", "EnvironmentChunk3": "ChunkStone3",
          "EnvironmentChunkWood": "ChunkWood1", "EnvironmentChunkWood2": "ChunkWood2", "EnvironmentChunkWood3": "ChunkWood3",
          # a broken cannonball's bits (its breakEffect BreakParticleBig's BreakChunks: StoneChunk1..4 - their material
          # the same Wall, floortiles2c - Chunk.tga): their meshes centred on their middle - a Rigidbody turns about its
          # mass's centre, and theirs lie off their pivots (BrainChunk's all on one side of it)
          "StoneChunk1": "ChunkBreak1", "StoneChunk2": "ChunkBreak2", "StoneChunk3": "ChunkBreak3", "StoneChunk4": "ChunkBreak4"}
CENTRED = {"ChunkBreak1", "ChunkBreak2", "ChunkBreak3", "ChunkBreak4"}


def comp(go, kind):
    for c in go.m_Components:
        try:
            r = c.read()
        except Exception:
            continue
        if r.object_reader.type.name == kind:
            return r
    return None


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--out", default="assets_build/Mods/UltraSam/Models")
    a = ap.parse_args()
    try:
        import UnityPy
        from UnityPy.helpers.MeshHelper import MeshHandler
    except ImportError:
        print("UnityPy missing", file=sys.stderr)
        return 2
    aa = Path(a.game) / "ULTRAKILL_Data" / "StreamingAssets" / "aa" / "StandaloneWindows64"
    env = UnityPy.load(*[str(aa / b) for b in BUNDLES])
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    left = dict(CHUNKS)
    tex_done = False
    for o in env.objects:
        if o.type.name != "GameObject":
            continue
        go = o.read()
        if go.m_Name not in left:
            continue
        tr = comp(go, "Transform")
        # (the prefab itself - its root: StoneChunk2 and 4 are names of parts of other prefabs too, scaled their own way,
        # in another material - StoneRough2, rock_04)
        if tr is None or (tr.m_Father and tr.m_Father.path_id):
            continue
        ours = left.pop(go.m_Name)
        s = tr.m_LocalScale
        mesh = comp(go, "MeshFilter").m_Mesh.read()
        h = MeshHandler(mesh)
        h.process()
        verts = [(v[0] * s.x, v[1] * s.y, v[2] * s.z) for v in h.m_Vertices]
        if ours in CENTRED:
            mid = [(min(v[j] for v in verts) + max(v[j] for v in verts)) / 2.0 for j in range(3)]
            verts = [(v[0] - mid[0], v[1] - mid[1], v[2] - mid[2]) for v in verts]
        nrms = h.m_Normals or [(0.0, 1.0, 0.0)] * len(verts)
        uvs = h.m_UV0 or [(0.0, 0.0)] * len(verts)
        tris = [t for sub in h.get_triangles() for t in sub]
        if not tex_done:
            mat = comp(go, "MeshRenderer").m_Materials[0].read()
            for tn, e in mat.m_SavedProperties.m_TexEnvs:
                if tn == "_MainTex" and e.m_Texture.m_PathID != 0:
                    e.m_Texture.read().image.convert("RGBA").save(out / "Chunk.tga")
                    tex_done = True
                    print(f"Chunk.tga <- {e.m_Texture.read().m_Name} (material {mat.m_Name})")
        blob = bytearray(b"USMD" + struct.pack("<i", 1) + b"Chunk.tga".ljust(64, b"\0"))
        blob += struct.pack("<ii", len(verts), len(tris) * 3)
        for v, n, uv in zip(verts, nrms, uvs):
            blob += struct.pack("<8f", v[0], v[1], -v[2], n[0], n[1], -n[2], uv[0], 1.0 - uv[1])
        for t in tris:
            blob += struct.pack("<3I", t[0], t[2], t[1])
        (out / f"{ours}.usmd").write_bytes(bytes(blob))
        lo = [round(min(v[j] for v in verts), 3) for j in range(3)]
        hi = [round(max(v[j] for v in verts), 3) for j in range(3)]
        print(f"{ours}.usmd <- {go.m_Name}: mesh {mesh.m_Name}, {len(verts)} vertices, {len(tris)} triangles, "
              f"from {lo} to {hi} u")
    if left:
        print("not found:", ", ".join(left), file=sys.stderr)
    return 0 if not left and tex_done else 1


if __name__ == "__main__":
    sys.exit(main())
