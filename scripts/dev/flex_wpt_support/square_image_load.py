"""Read the image assignment only after a forced layout and a verified load event."""
import base64
from copy import deepcopy
import re
import struct

from grid_wpt_support import png


def transparent(data):
    chunks = png._chunks(base64.b64decode(data, validate=True))
    _, header = next(chunks)
    if len(header) != 13:
        raise ValueError("bad PNG header")
    w, h, *mode = struct.unpack(">IIBBBBB", header)
    if mode != [8, 6, 0, 0, 0] or not 0 < min(w, h) <= max(w, h) <= 2048:
        raise ValueError("expected noninterlaced RGBA image")
    compressed, _, _ = png._parts(chunks, 6, 8)
    stride = 4*w+1
    decoded = png._inflate(compressed, stride*h)
    previous = bytearray(stride-1)
    for i in range(0, stride*h, stride):
        row = bytearray(decoded[i+1:i+stride])
        png._unfilter(decoded[i], row, previous, 4)
        if any(row[3::4]):
            raise ValueError("nontransparent image")
        previous = row
    return dict(image_width=w, image_height=h)


def stages(script, nodes):
    program = re.sub(r"(?m)^\s*//[^\n]*", "", script).strip()
    match = re.fullmatch(
        r"""var (\w+)\s*=\s*document\.getElementById\('([\w-]+)'\);\s*"""
        r"""\1\.onload\s*=\s*function\(\)\s*\{\s*document\.documentElement\.classList\.remove\('reftest-wait'\);"""
        r"""\s*\};\s*document\.body\.offsetHeight;\s*\1\.src\s*=\s*'data:image/png;base64,([A-Za-z0-9+/=]+)';""",
        program)
    if not match:
        raise ValueError("incomplete image readiness program")
    after = deepcopy(nodes)
    target, = [n for n in after if n["attrs"].get("id") == match[2]]
    if target["tag"] != "img" or target.get("image") != {"pending_image": True}:
        raise ValueError("not an unloaded image")
    target["image"] = transparent(match[3])
    target["image_source"] = "loaded-png"
    return [nodes, after]
