"""One-time migration of the existing assets. Runtime code loads GLB only.

Usage: python tools/convert_obj_to_glb.py [--root assets] [--force]
The shared character atlas stays external to avoid embedding it into every skin.
All map and tsuru textures are embedded. UV V is flipped to preserve the old renderer.
"""
import argparse
import array
import math
import sys
from pathlib import Path
from glb_builder import GlbBuilder


def convert(source, texture, embed):
    positions, normals, uvs = [], [], []
    vertex_map = {}
    output_positions, output_normals, output_uvs = array.array("f"), array.array("f"), array.array("f")
    indices = array.array("I")

    def resolve(index, values):
        i = int(index)
        if not i:
            raise ValueError(f"{source}: zero OBJ index")
        return i - 1 if i > 0 else len(values) + i

    def corner(token):
        parts = token.split("/")
        p = resolve(parts[0], positions)
        t = resolve(parts[1], uvs) if len(parts) > 1 and parts[1] else -1
        n = resolve(parts[2], normals) if len(parts) > 2 and parts[2] else -1
        if not 0 <= p < len(positions) or t >= len(uvs) or n >= len(normals):
            raise ValueError(f"{source}: invalid face index")
        return p, t, n

    with source.open(encoding="utf-8") as file:
        for line in file:
            fields = line.split("#", 1)[0].split()
            if not fields:
                continue
            if fields[0] == "v":
                positions.append(tuple(map(float, fields[1:4])))
            elif fields[0] == "vn":
                normals.append(tuple(map(float, fields[1:4])))
            elif fields[0] == "vt":
                uvs.append(tuple(map(float, fields[1:3])))
            elif fields[0] == "f":
                face = [corner(token) for token in fields[1:]]
                for i in range(1, len(face) - 1):
                    triangle = [face[0], face[i], face[i + 1]]
                    fallback = None
                    if any(c[2] < 0 for c in triangle):
                        a, b, c = (positions[item[0]] for item in triangle)
                        ab, ac = [b[j] - a[j] for j in range(3)], [c[j] - a[j] for j in range(3)]
                        normal = (ab[1]*ac[2]-ab[2]*ac[1], ab[2]*ac[0]-ab[0]*ac[2], ab[0]*ac[1]-ab[1]*ac[0])
                        length = max(1e-12, math.sqrt(sum(n*n for n in normal)))
                        fallback = tuple(n / length for n in normal)
                    # The old runtime used the first corner's normal for the whole triangle.
                    # Keep that appearance during migration, including hard edges.
                    normal = normals[triangle[0][2]] if triangle[0][2] >= 0 else fallback
                    for p, t, _ in triangle:
                        key = p, t, normal
                        if key not in vertex_map:
                            vertex_map[key] = len(vertex_map)
                            output_positions.extend(positions[p])
                            output_normals.extend(normal)
                            u, v = uvs[t] if t >= 0 else (0, 0)
                            output_uvs.extend((u, 1 - v))
                        indices.append(vertex_map[key])
    if not indices:
        raise ValueError(f"{source}: no triangles")
    if sys.byteorder != "little":
        for values in (output_positions, output_normals, output_uvs, indices):
            values.byteswap()
    builder = GlbBuilder()
    count = len(vertex_map)
    lower = [min(output_positions[c::3]) for c in range(3)]
    upper = [max(output_positions[c::3]) for c in range(3)]
    p = builder.accessor(output_positions.tobytes(), 5126, "VEC3", count, min=lower, max=upper)
    n = builder.accessor(output_normals.tobytes(), 5126, "VEC3", count)
    t = builder.accessor(output_uvs.tobytes(), 5126, "VEC2", count)
    idx = builder.accessor(indices.tobytes(), 5125, "SCALAR", len(indices))
    doc = builder.document
    primitive = {"attributes": {"POSITION": p, "NORMAL": n, "TEXCOORD_0": t}, "indices": idx}
    if texture and texture.is_file():
        if embed:
            doc["images"] = [{"bufferView": builder.view(texture.read_bytes()), "mimeType": "image/png"}]
        else:
            doc["images"] = [{"uri": "../textures/" + texture.name}]
        doc["samplers"] = [{"magFilter": 9728, "minFilter": 9728, "wrapS": 33071, "wrapT": 33071}]
        doc["textures"] = [{"source": 0, "sampler": 0}]
        doc["materials"] = [{"pbrMetallicRoughness": {"baseColorTexture": {"index": 0},
                                                       "metallicFactor": 0, "roughnessFactor": 1},
                              "doubleSided": True}]
        primitive["material"] = 0
    doc["meshes"] = [{"name": source.stem, "primitives": [primitive]}]
    doc["nodes"] = [{"name": source.stem, "mesh": 0}]
    doc["scenes"] = [{"nodes": [0]}]
    doc["scene"] = 0
    target = source.with_suffix(".glb")
    builder.save(target)
    print(f"{target}: {count:,} vertices, {len(indices)//3:,} triangles", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path("assets"))
    parser.add_argument("--force", action="store_true")
    args = parser.parse_args()
    for folder in ("maps", "characters"):
        for source in sorted((args.root / folder).glob("*.obj")):
            if source.with_suffix(".glb").exists() and not args.force:
                continue
            if folder == "characters":
                texture = args.root / "textures" / ("tsuru.png" if source.stem == "tsuru" else "character_atlas.png")
            else:
                texture = args.root / "textures" / ("difficulty.png" if source.stem == "dificil" else source.stem + ".png")
            convert(source, texture, folder == "maps" or source.stem == "tsuru")
