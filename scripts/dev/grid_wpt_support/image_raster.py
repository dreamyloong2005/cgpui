"""Expand verified unscaled image commands to opaque RGB paint rectangles.

The native element supplies the image ID, bounds and stacking order. The
pixels come only from the authenticated source assigned to that element.
No reference pixels are used in the test command stream.
"""


def scanlines(data, x, y):
    w, h = data["image_width"], data["image_height"]
    if type(w) is not int or type(h) is not int or min(w, h) < 1 or w*h > 4096:
        raise ValueError("unsupported image dimensions")
    if len(data["texels"]) != 6*w*h:
        raise ValueError("missing opaque image samples")
    raw = bytes.fromhex(data["texels"])
    if len(raw) != 3*w*h:
        raise ValueError("malformed image samples")
    layers = []
    for row in range(h):
        start = 0
        while start < w:
            offset = (row*w + start)*3
            rgb = raw[offset:offset+3]
            end = start+1
            while end < w:
                offset += 3
                if raw[offset:offset+3] != rgb:
                    break
                end += 1
            layers.append([x+start, y+row, end-start, 1, *rgb])
            start = end
    return layers


def expand(case, commands):
    assets = case.get("images", [])
    output = []
    seen = set()
    for cmd in commands:
        x, y, width, height, tag, index, reserved = cmd
        if tag != -1:
            output.append(cmd)
            continue
        if (reserved != 0 or int(index) != index or not 1 <= index <= len(assets)
                or index in seen):
            raise ValueError("bad native image id")
        seen.add(index)
        asset = assets[int(index)-1]
        if ("texels" not in asset or width != asset["image_width"]
                or height != asset["image_height"]):
            raise ValueError("invalid or scaled native image command")
        output.extend(scanlines(asset, x, y))
    if len(seen) != sum("texels" in asset for asset in assets):
        raise ValueError("missing native image command")
    return output
