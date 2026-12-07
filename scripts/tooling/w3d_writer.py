"""Writes small Westwood 3D (.w3d) models of our own: untextured meshes with one colour each, on one bone,
gathered in an HLOD (the layout of the engine's Core/Libraries/Source/WWVegas/WW3D2/w3d_file.h). Used by the model
generators in assets/generalsx-big (a "<name>.w3d.py" there is packed as "<name>.w3d", scripts/tooling/build_big.py),
so our models live in the repository as source, not as binaries.

A mesh whose name starts with HOUSECOLOR takes its owner's colour in the game (W3DAssetManager::Recolor_Mesh sets its
vertex material's ambient and diffuse to the house colour), the others keep their colour.
"""

import math
import struct

MESH = 0x00000000
VERTICES = 0x00000002
VERTEX_NORMALS = 0x00000003
MESH_HEADER3 = 0x0000001F
TRIANGLES = 0x00000020
VERTEX_SHADE_INDICES = 0x00000022
MATERIAL_INFO = 0x00000028
SHADERS = 0x00000029
VERTEX_MATERIALS = 0x0000002A
VERTEX_MATERIAL = 0x0000002B
VERTEX_MATERIAL_NAME = 0x0000002C
VERTEX_MATERIAL_INFO = 0x0000002D
MATERIAL_PASS = 0x00000038
VERTEX_MATERIAL_IDS = 0x00000039
SHADER_IDS = 0x0000003A
HIERARCHY = 0x00000100
HIERARCHY_HEADER = 0x00000101
PIVOTS = 0x00000102
HLOD = 0x00000700
HLOD_HEADER = 0x00000701
HLOD_LOD_ARRAY = 0x00000702
HLOD_SUB_OBJECT_ARRAY_HEADER = 0x00000703
HLOD_SUB_OBJECT = 0x00000704

MESH_VERSION = (4 << 16) | 2
HIERARCHY_VERSION = (4 << 16) | 1
HLOD_VERSION = (1 << 16) | 0
VERTEX_CHANNEL_LOCATION = 0x1
VERTEX_CHANNEL_NORMAL = 0x2
FACE_CHANNEL_FACE = 0x1
NAME_LENGTH = 16


def chunk(kind, body, container=False):
    return struct.pack("<II", kind, len(body) | (0x80000000 if container else 0)) + body


def name_field(text, length=NAME_LENGTH):
    data = text.encode("ascii")
    if len(data) >= length:
        raise ValueError(f"name too long for W3D ({length - 1} characters at most): {text}")
    return data + b"\0" * (length - len(data))


def subtract(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def normalized(v):
    length = math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])
    return (v[0] / length, v[1] / length, v[2] / length) if length > 1e-12 else (0.0, 0.0, 1.0)


class Mesh:
    """Flat-shaded triangles (each face its own three vertices, so its normal is the face's) in one colour."""

    def __init__(self, name, color):
        self.name = name
        self.color = color  # (r, g, b), 0-255
        self.positions = []
        self.normals = []
        self.triangles = []

    def triangle(self, a, b, c, two_sided=False):
        """Counter-clockwise seen from the side the face shows (its normal points there)."""
        normal = normalized(cross(subtract(b, a), subtract(c, a)))
        first = len(self.positions)
        self.positions += [a, b, c]
        self.normals += [normal] * 3
        self.triangles.append((first, first + 1, first + 2, normal))
        if two_sided:
            self.triangle(a, c, b)

    def quad(self, a, b, c, d, two_sided=False):
        self.triangle(a, b, c, two_sided)
        self.triangle(a, c, d, two_sided)

    def bytes(self, container):
        count = len(self.positions)
        low = tuple(min(p[k] for p in self.positions) for k in range(3))
        high = tuple(max(p[k] for p in self.positions) for k in range(3))
        center = tuple((low[k] + high[k]) / 2 for k in range(3))
        radius = max(math.dist(center, p) for p in self.positions)
        header = (struct.pack("<II", MESH_VERSION, 0) + name_field(self.name) + name_field(container) +
                  struct.pack("<IIIIiII", len(self.triangles), count, 1, 0, 0, 0, 0) +
                  struct.pack("<II", VERTEX_CHANNEL_LOCATION | VERTEX_CHANNEL_NORMAL, FACE_CHANNEL_FACE) +
                  struct.pack("<3f3f3ff", *low, *high, *center, radius))
        vertices = b"".join(struct.pack("<3f", *p) for p in self.positions)
        normals = b"".join(struct.pack("<3f", *n) for n in self.normals)
        triangles = b""
        for a, b, c, normal in self.triangles:
            distance = sum(normal[k] * self.positions[a][k] for k in range(3))
            triangles += struct.pack("<4I3ff", a, b, c, 0, *normal, distance)
        shade = b"".join(struct.pack("<I", i) for i in range(count))
        r, g, b = self.color
        # Lit by the scene: ambient and diffuse in the mesh's colour, no specular, no emissive.
        material = (struct.pack("<I", 0) + bytes((r, g, b, 0)) + bytes((r, g, b, 0)) + bytes((0, 0, 0, 0)) +
                    bytes((0, 0, 0, 0)) + struct.pack("<fff", 1.0, 1.0, 0.0))
        vertex_materials = chunk(VERTEX_MATERIALS, chunk(VERTEX_MATERIAL,
                                                         chunk(VERTEX_MATERIAL_NAME, name_field(self.name)) +
                                                         chunk(VERTEX_MATERIAL_INFO, material), True), True)
        # Opaque, depth tested and written, no texture (w3d_file.h's defaults).
        shader = bytes((3, 1, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0))
        material_pass = chunk(MATERIAL_PASS, chunk(VERTEX_MATERIAL_IDS, struct.pack("<I", 0)) +
                              chunk(SHADER_IDS, struct.pack("<I", 0)), True)
        body = (chunk(MESH_HEADER3, header) + chunk(VERTICES, vertices) + chunk(VERTEX_NORMALS, normals) +
                chunk(TRIANGLES, triangles) + chunk(VERTEX_SHADE_INDICES, shade) +
                chunk(MATERIAL_INFO, struct.pack("<4I", 1, 1, 1, 0)) + chunk(SHADERS, shader) + vertex_materials +
                material_pass)
        return chunk(MESH, body, True)


def model_file(name, meshes):
    """A model of meshes on its root bone: the meshes, a skeleton of one pivot and the HLOD that names them."""
    upper = name.upper()
    pivots = name_field("ROOTTRANSFORM") + struct.pack("<I3f3f4f", 0xFFFFFFFF, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1)
    hierarchy = chunk(HIERARCHY, chunk(HIERARCHY_HEADER, struct.pack("<I", HIERARCHY_VERSION) + name_field(upper) +
                                       struct.pack("<I3f", 1, 0, 0, 0)) + chunk(PIVOTS, pivots), True)
    sub_objects = chunk(HLOD_SUB_OBJECT_ARRAY_HEADER, struct.pack("<If", len(meshes), 0.0))
    for mesh in meshes:
        sub_objects += chunk(HLOD_SUB_OBJECT, struct.pack("<I", 0) + name_field(f"{upper}.{mesh.name}", 2 * NAME_LENGTH))
    hlod = chunk(HLOD, chunk(HLOD_HEADER, struct.pack("<II", HLOD_VERSION, 1) + name_field(upper) + name_field(upper)) +
                 chunk(HLOD_LOD_ARRAY, sub_objects, True), True)
    return b"".join(mesh.bytes(upper) for mesh in meshes) + hierarchy + hlod
