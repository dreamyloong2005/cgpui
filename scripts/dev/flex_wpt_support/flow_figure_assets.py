"""Check opaque source samples, with no colour-management transform."""
from hashlib import sha256

from grid_wpt_support import png


def resource(path, url, image):
    raw = path.read_bytes()
    size = [image["image_width"], image["image_height"]]
    if url.endswith(".png"):
        # The PNGs are pinned by the corpus. Validate all chunk CRCs, including
        # the private profile on solidblue. Both pages use the identical file;
        # compare its native sample values rather than simulating ICC conversion.
        offset, content = 8, bytearray(raw[:8])
        for tag, payload in png._chunks(raw):
            end = offset + 12 + len(payload)
            if tag != b"iCCP":
                content.extend(raw[offset:end])
            elif not url.endswith("/solidblue.png") or not payload.startswith(b"ICC Profile\0\0"):
                raise ValueError("unknown figure profile")
            offset = end
        info = png.describe(bytes(content) + raw[offset:])
        if size != [info["image_width"], info["image_height"]]:
            raise ValueError("inconsistent PNG size")
        rgb = int.from_bytes(bytes(info["image_" + c] for c in "rgb"), "big")
    else:
        # _image has already verified that the SVG is a single full green rect.
        if not image.get("svg_ratio_only") or not url.endswith(".svg"):
            raise ValueError("unsupported figure resource")
        rgb = 0x008000
    return dict(source=url, size=size, rgb=rgb, sha256=sha256(raw).hexdigest())
