"""Minimal GLB 2.0 writer for asset migration and deterministic test fixtures."""
import json
import struct
from pathlib import Path


class GlbBuilder:
    def __init__(self):
        self.data = bytearray()
        self.document = {"asset": {"version": "2.0", "generator": "Shell3D asset tools"},
                         "bufferViews": [], "accessors": []}

    def view(self, data, **properties):
        self.data.extend(b"\0" * (-len(self.data) % 4))
        index = len(self.document["bufferViews"])
        self.document["bufferViews"].append({"buffer": 0, "byteOffset": len(self.data),
                                             "byteLength": len(data), **properties})
        self.data.extend(data)
        return index

    def accessor(self, data, component_type, shape, count, **properties):
        view = self.view(data)
        index = len(self.document["accessors"])
        self.document["accessors"].append({"bufferView": view, "componentType": component_type,
                                           "type": shape, "count": count, **properties})
        return index

    def floats(self, values, shape, **properties):
        widths = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
        return self.accessor(struct.pack(f"<{len(values)}f", *values), 5126, shape,
                             len(values) // widths[shape], **properties)

    def save(self, path):
        self.document["buffers"] = [{"byteLength": len(self.data)}]
        document = json.dumps(self.document, separators=(",", ":"), ensure_ascii=True).encode()
        document += b" " * (-len(document) % 4)
        binary = self.data + b"\0" * (-len(self.data) % 4)
        length = 12 + 8 + len(document) + 8 + len(binary)
        Path(path).write_bytes(struct.pack("<III", 0x46546C67, 2, length)
                              + struct.pack("<II", len(document), 0x4E4F534A) + document
                              + struct.pack("<II", len(binary), 0x004E4942) + binary)
