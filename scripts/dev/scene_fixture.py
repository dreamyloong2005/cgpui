#!/usr/bin/env python3
"""Generate plain, textured and nested folded sailboats as GLB and glTF + BIN."""

import argparse
import json
import math
from pathlib import Path
from struct import iter_unpack, pack

from scene_nested import nest
from scene_sails import decorate


def edges(ring):
    return zip(ring, ring[1:] + ring[:1])


def paper(outline, thickness):
    """Closed sheet, counterclockwise from +Z. The first vertex anchors the folds."""
    back = [(x, y, z - thickness) for x, y, z in outline]
    for i in range(1, len(outline) - 1):
        yield outline[0], outline[i], outline[i + 1]
        yield back[0], back[i + 1], back[i]
    for (a, b), (c, d) in zip(edges(outline), edges(back)):
        yield a, c, b
        yield b, c, d


def hull():
    # Stern, keel, rising bow and a low notch where the two gunwales meet.
    rim = [(-.99, -.16, 0), (-.62, -.69, 0), (.49, -.69, 0),
           (.99, -.125, 0), (.13, -.25, 0)]
    for a, b in edges(rim):
        yield a, b, (.09, -.45, .365)
        yield b, a, (.09, -.45, -.365)


def boat():
    # Stable mesh IDs are 1-based in this order. Each sail folds along a
    # diagonal from the head to the raised third point on its lower edge.
    yield "Lagoon hull", (.035, .82, .77), hull()
    yield "Ivory mainsail", (1, .97, .86), paper([
        (-.098, .85, 0), (-.875, -.11, -.055), (-.485, -.115, .22), (-.092, -.055, -.01)], .033)
    yield "Marigold jib", (1, .53, .09), paper([
        (.004, .65, .005), (.015, -.055, .005), (.33, -.104, .18), (.799, -.084, -.10)], .033)
    yield "Slate mast", (.37, .57, .75), paper([
        (-.064, .97, .022), (-.064, -.42, .022), (-.02, -.42, .022), (-.02, .97, .022)], .06)
    yield "Coral pennant", (1, .20, .24), paper([
        (-.025, .958, .008), (-.025, .80, .008), (.34, .89, -.05)], .025)


def normal(a, b, c):
    x, y, z = (q - p for p, q in zip(a, b))
    u, v, w = (q - p for p, q in zip(a, c))
    cross = (y * w - z * v, z * u - x * w, x * v - y * u)
    length = math.hypot(*cross)
    return tuple(value / length for value in cross)


def model():
    data = bytearray()
    views, accessors, meshes, materials = [], [], [], []

    def add_view(payload, **layout):
        data.extend(b"\0" * (-len(data) % 4))
        views.append(dict(buffer=0, byteOffset=len(data), byteLength=len(payload), **layout))
        data.extend(payload)
        return len(views) - 1

    for name, rgb, triangles in boat():
        # Split vertices at hard folds, but share them across coplanar triangles.
        vertices, indices = {}, []
        for face in triangles:
            direction = normal(*face)
            for point in face:
                vertex = pack("<6f", *point, *direction)
                indices.append(vertices.setdefault(vertex, len(vertices)))
        packed = b"".join(vertices)
        position = len(accessors)
        attributes = add_view(packed, byteStride=24, target=34962)
        elements = add_view(pack(f"<{len(indices)}H", *indices), target=34963)
        # Derive bounds from the actual binary32 coordinates, not Python doubles.
        axes = list(zip(*iter_unpack("<3f12x", packed)))
        vector = dict(bufferView=attributes, componentType=5126, count=len(vertices), type="VEC3")
        accessors.append(dict(vector, min=list(map(min, axes)), max=list(map(max, axes))))
        accessors.append(dict(vector, byteOffset=12))
        accessors.append(dict(bufferView=elements, componentType=5123, count=len(indices), type="SCALAR"))
        primitive = dict(attributes={"POSITION": position, "NORMAL": position + 1},
                         indices=position + 2, material=len(materials), mode=4)
        meshes.append(dict(name=name, primitives=[primitive]))
        materials.append(dict(name=name, pbrMetallicRoughness={"baseColorFactor": [*rgb, 1]}))
    nodes = [dict(mesh=i) for i in range(len(meshes))]
    root = dict(asset={"version": "2.0", "generator": "CGPUI folded sailboat"},
                scene=0, scenes=[dict(nodes=list(range(len(nodes))))], nodes=nodes,
                meshes=meshes, materials=materials, buffers=[dict(byteLength=len(data))],
                bufferViews=views, accessors=accessors)
    return root, bytes(data)


def chunk(tag, data, padding):
    data += padding * (-len(data) % 4)
    return pack("<I4s", len(data), tag) + data


def write_pair(output, stem, root, binary):
    embedded = json.dumps(root, separators=(",", ":"), allow_nan=False).encode()
    chunks = chunk(b"JSON", embedded, b" ") + chunk(b"BIN\0", binary, b"\0")
    glb = pack("<4sII", b"glTF", 2, 12 + len(chunks)) + chunks
    root["buffers"][0]["uri"] = stem + ".bin"
    external = (json.dumps(root, indent=2, allow_nan=False) + "\n").encode()
    for suffix, data in ((".glb", glb), (".gltf", external), (".bin", binary)):
        with (output / (stem + suffix)).open("xb") as stream:
            stream.write(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, metavar="NEW_DIR", help="New directory under an existing parent")
    output = parser.parse_args().output
    try:
        output.mkdir()
    except OSError as error:
        parser.error(f"cannot create output directory: {error}")
    try:
        write_pair(output, "boat", *model())
        write_pair(output, "regatta", *decorate(*model()))
        write_pair(output, "nested", *nest(*decorate(*model())))
    except OSError as error:
        parser.exit(1, f"incomplete fixture in {output}: {error}\n")
    print(f"Folded sailboat: {output} (boat.glb, boat.gltf, boat.bin; regatta.glb, regatta.gltf, regatta.bin; "
          "nested.glb, nested.gltf, nested.bin)")


if __name__ == "__main__":
    main()
