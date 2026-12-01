"""Create small, original GLB fixtures. No downloads or third-party assets required."""
import copy
import json
import math
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from glb_builder import GlbBuilder

ROOT = Path(__file__).resolve().parent / "fixtures"
ROOT.mkdir(exist_ok=True)


def translation(x, y, z):
    return [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, y, z, 1]


def rig():
    builder = GlbBuilder()
    doc = builder.document
    positions = [-.25, 0, 0, .25, 0, 0, -.25, 1, 0, .25, 1, 0, -.25, 2, 0, .25, 2, 0]
    interleaved = []
    for i in range(6):
        interleaved.extend(positions[i*3:i*3+3] + [0, 0, 1])
    view = builder.view(struct.pack("<36f", *interleaved), byteStride=24)
    p = len(doc["accessors"])
    doc["accessors"].append({"bufferView": view, "componentType": 5126, "type": "VEC3", "count": 6,
                             "min": [-.25, 0, 0], "max": [.25, 2, 0]})
    n = len(doc["accessors"])
    doc["accessors"].append({"bufferView": view, "byteOffset": 12, "componentType": 5126, "type": "VEC3", "count": 6})
    joints = builder.accessor(bytes([0, 0, 0, 0]*2 + [0, 1, 0, 0]*2 + [1, 0, 0, 0]*2), 5121, "VEC4", 6)
    weights = builder.accessor(bytes([255, 0, 0, 0]*2 + [128, 127, 0, 0]*2 + [255, 0, 0, 0]*2), 5121, "VEC4", 6, normalized=True)
    indices = builder.accessor(struct.pack("<12H", 0, 1, 2, 2, 1, 3, 2, 3, 4, 4, 3, 5), 5123, "SCALAR", 12)
    ibm = builder.floats(translation(.4, .2, 0) + translation(.4, -.8, 0), "MAT4")
    times = builder.floats([0, 1, 2], "SCALAR", min=[0], max=[2])
    rotations = builder.floats([0, 0, 0, 1, 0, 0, math.sqrt(.5), math.sqrt(.5), 0, 0, 0, 1], "VEC4")
    doc["meshes"] = [{"primitives": [{"attributes": {"POSITION": p, "NORMAL": n, "JOINTS_0": joints, "WEIGHTS_0": weights},
                                      "indices": indices, "material": 0}]}]
    doc["materials"] = [{"pbrMetallicRoughness": {"baseColorFactor": [1, .35, .12, 1]}}]
    # Parent/mesh transforms ensure the test exercises inverse(meshWorld), not just identity nodes.
    doc["nodes"] = [{"name": "parent", "translation": [.3, 0, 0], "children": [1, 2]},
                    {"name": "mesh", "mesh": 0, "skin": 0, "translation": [.4, .2, 0]},
                    {"name": "root_joint", "children": [3]},
                    {"name": "tip_joint", "translation": [0, 1, 0]}]
    doc["skins"] = [{"name": "two_bone_skeleton", "joints": [2, 3], "inverseBindMatrices": ibm}]
    doc["scenes"] = [{"nodes": [0]}]
    doc["scene"] = 0
    doc["animations"] = [{"name": "bend", "samplers": [{"input": times, "output": rotations}],
                          "channels": [{"sampler": 0, "target": {"node": 3, "path": "rotation"}}]}]
    # Independent clips exercise STEP and glTF's dt-scaled cubic Hermite tangents.
    translations = builder.floats([.4, .2, 0, 2.4, .2, 0, .4, .2, 0], "VEC3")
    cubic = builder.floats([0, 0, 0, .4, .2, 0, 2, 0, 0,
                            2, 0, 0, 2.4, .2, 0, 0, 0, 0,
                            0, 0, 0, .4, .2, 0, 0, 0, 0], "VEC3")
    for name, output, mode in [("step", translations, "STEP"), ("cubic", cubic, "CUBICSPLINE")]:
        doc["animations"].append({"name": name, "samplers": [{"input": times, "output": output, "interpolation": mode}],
                                   "channels": [{"sampler": 0, "target": {"node": 1, "path": "translation"}}]})
    # Quaternion cubic interpolation also requires normalization after sampling.
    cubic_rotation = builder.floats([0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0,
                                     0, 0, 0, 0, 0, 0, math.sqrt(.5), math.sqrt(.5), 0, 0, 0, 0,
                                     0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0], "VEC4")
    doc["animations"].append({"name": "cubic_rotation", "samplers": [{"input": times, "output": cubic_rotation, "interpolation": "CUBICSPLINE"}],
                               "channels": [{"sampler": 0, "target": {"node": 3, "path": "rotation"}}]})
    builder.save(ROOT / "rigged.glb")

    duplicate = copy.deepcopy(doc)
    doc["nodes"][0]["children"].append(0)
    builder.save(ROOT / "cycle.glb")
    builder.document = copy.deepcopy(duplicate)
    builder.document["accessors"][p]["count"] = 100000
    builder.save(ROOT / "out_of_bounds.glb")
    builder.document = copy.deepcopy(duplicate)
    builder.document["extensionsRequired"] = ["KHR_draco_mesh_compression"]
    builder.save(ROOT / "compressed.glb")
    builder.document = copy.deepcopy(duplicate)
    builder.document["nodes"][1]["skin"] = 9
    builder.save(ROOT / "bad_skin.glb")
    builder.document = duplicate
    data = (ROOT / "rigged.glb").read_bytes()
    (ROOT / "truncated.glb").write_bytes(data[:-7])


def sparse_scene():
    builder = GlbBuilder()
    doc = builder.document
    index_view = builder.view(bytes([0, 1, 2]))
    values_view = builder.view(struct.pack("<9f", 0, 0, 0, 1, 0, 0, 0, 1, 0))
    doc["accessors"].append({"componentType": 5126, "type": "VEC3", "count": 3,
                             "min": [0, 0, 0], "max": [1, 1, 0],
                             "sparse": {"count": 3, "indices": {"bufferView": index_view, "componentType": 5121},
                                        "values": {"bufferView": values_view}}})
    doc["meshes"] = [{"primitives": [{"attributes": {"POSITION": 0}}]}]
    doc["nodes"] = [{"translation": [2, 3, 4], "children": [1]}, {"mesh": 0, "scale": [2, 2, 2]},
                    {"mesh": 0, "translation": [100, 100, 100]}]
    doc["scenes"] = [{"nodes": [0]}, {"nodes": [2]}]
    doc["scene"] = 0
    builder.save(ROOT / "sparse.glb")


rig()
sparse_scene()
print("Generated GLB fixtures")
