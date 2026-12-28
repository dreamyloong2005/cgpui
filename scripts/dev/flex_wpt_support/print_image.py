"""Single-image print mismatch: sample the actual draw, including its fragment clip."""
from hashlib import sha256
from math import ceil, isfinite
import re

from . import print_gif
from .position_source import declarations


def build(path, row, ref):
    if (ref != "/common/blank.html" or row["urls"] != ["/css/css-flexbox/" + path.name]
            or (path.parents[2] / "common/blank.html").read_bytes().strip()):
        raise ValueError("expected an empty print reference")
    source = re.sub(r"<!--.*?-->", "", path.read_text(encoding="utf8"), flags=re.S)
    head, css, body = re.split(r"</?style>", source)
    if (head.count('<link rel="mismatch" href="' + ref + '">') != 1 or
            re.sub(r'<!DOCTYPE html>|<meta charset="utf-8">|<link rel="(?:help|author|mismatch)" [^<>]*>',
                   "", head).strip()):
        raise ValueError("unmodeled print styles or metadata")
    markup = re.fullmatch(r'\s*<dl id="(\w+)">\s*<dd id="(\w+)">\s*', body)
    if not markup:
        raise ValueError("expected a single definition")
    # Extract the URL before parsing semicolon-delimited declarations.
    payload, = re.findall(r"url\(data:image/gif;base64,([A-Za-z0-9+/=]+)\)", css)
    css = css.replace("url(data:image/gif;base64," + payload + ")", "image")
    rules = re.fullmatch(r"\s*#(\w+)\s*\{([^{}]*)\}\s*#(\w+)\s*\{([^{}]*)\}\s*", css)
    if not rules or (rules[1], rules[3]) != markup.groups():
        raise ValueError("unexpected print selectors")
    host, item = (dict(declarations(rules[k])) for k in (2, 4))
    height = re.fullmatch(r"([0-9.]+)em", host.pop("height"))
    if (not height or host != {"writing-mode": "vertical-rl", "display": "-webkit-inline-box"}
            or item != {"overflow-x": "scroll", "height": "fit-content", "content": "image"}):
        raise ValueError("unsupported legacy inline box")
    w, h, rgba = print_gif.decode(payload)
    # UA defaults: 16px initial font, 40px dd inline-start margin. The legacy
    # single item has no box-flex; the scroll host uses overlay scrollbars.
    child = dict(style="writing-mode:vertical-rl;flex:none", image_width=w, image_height=h,
                 margin_pixels_top=40, height_fit_content=True, scrollable_x=True, scrollable_y=True)
    box = dict(style="display:inline-flex;writing-mode:vertical-rl", height=float(height[1])*16,
               children=[child])
    return dict(kind="print", comparison="nonblank-image-pages", sheet=(768, 960, 0),
                index=1, box=box, rgba=rgba.hex(), source_sha256=sha256(rgba).hexdigest())


def compare(case, answer):
    sw, sh, *frames = map(float, answer.split())
    source, = case["box"]["children"]
    if ((sw, sh) != (source["image_width"], source["image_height"]) or not frames or len(frames) % 8
            or len(frames) > 8 * 16 or not all(map(isfinite, frames))):
        raise ValueError("incomplete image fragments")
    rgba = bytes.fromhex(case["rgba"])
    if len(rgba) != sw * sh * 4 or sha256(rgba).hexdigest() != case["source_sha256"]:
        raise ValueError("inconsistent decoded image")
    pages = []
    width, height, margin = case["sheet"]
    for x, y, w, h, left, top, cw, ch in zip(*[iter(frames)] * 8):
        if (min(w, h, cw, ch) < 0 or min(left, top) < margin
                or left+cw > margin+width or top+ch > margin+height):
            raise ValueError("invalid page geometry")
        count = 0
        for j in range(ceil(max(top, y)-.5), ceil(min(top+ch, y+h)-.5)):
            for i in range(ceil(max(left, x)-.5), ceil(min(left+cw, x+w)-.5)):
                u, v = int((i+.5-x)*sw/w), int((j+.5-y)*sh/h)
                a = 4 * (v * int(sw) + u)
                r, g, b, alpha = rgba[a:a+4]
                count += int(bool(alpha and min(r, g, b) < 255))
        pages.append(dict(bounds=[x, y, w, h], clip=[left, top, cw, ch], nonwhite_pixels=count))
    # A mismatch caused solely by an extra blank page is not crash evidence.
    valid = len(pages) == 1 and pages[0]["nonwhite_pixels"] > 0
    return dict(status="passed" if valid else "failed", actual=pages, pages=len(pages))
