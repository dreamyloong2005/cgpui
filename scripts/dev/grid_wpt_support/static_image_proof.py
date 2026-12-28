"""Absolute image baselines: compare the complete image and both overflow policies."""
from collections import Counter
from hashlib import sha256
from itertools import product

from . import pixels, static_overflow_proof as overflow

PREFIX = overflow.PREFIX
PNG = "abspos/support/colors-8x16.png"
PNG_SHA = "af16316c36792f26c1b02ebec415a47b83264c48798b1ebdaf90d2b44221d754"
PIN = {
    "align-self-img-001": "41cf77f908ae37d7cebe86568cf6c75f2663e22d216131e348ab46deb72962c8",
    "align-self-img-last-baseline-001": "085781639cb7f309619ead799b5cbf9950c91e781779c43fa2a6a6567f651949",
    "justify-self-img-001": "2dd22486e825b723d6650fc2e9482c5b369dd93bd831e6052d31732bb3237f04",
    "justify-self-img-last-baseline-001": "f25c7a452444b4929703f1ed8083e867f81eff406ed1c813a2109104f07069a3",
    "align-self-img-last-baseline-002": "7e9cd04dc140c8b5006686113e096243050a937d359ab254ada6b03432970e9f",
}
# Independent rows of the four opaque quadrants in colors-8x16.png.
COLORS = (([0, 0, 255], [0, 0, 0]), ([255, 128, 128], [0, 255, 0]))


def _image():
    texels = b"".join((bytes(a)*4 + bytes(b)*4)*8 for a, b in COLORS)
    return dict(image_width=8, image_height=16, texels=texels.hex())


def _pinned(grid, key):
    try:
        a, b = [(grid/(PREFIX+key+suffix)).read_bytes() for suffix in (".html", "-ref.html")]
        return sha256(a+b"\0"+b).hexdigest() == PIN[key] and sha256((grid/PNG).read_bytes()).hexdigest() == PNG_SHA
    except OSError:
        return False


def model(key):
    inline, last, external = key.startswith("justify"), "last" in key, key.endswith("002")
    prop = "justify-self" if inline else "align-self"
    px, py = (1, 2) if inline else (2, 1)
    main, cross = "0px 2px 0px", "3px 2px 3px"
    cols, rows = (main, cross) if inline else (cross, main)
    css = f"display:grid;grid-template-columns:{cols};grid-template-rows:{rows}"
    area = "grid-column-start:2;grid-column-end:3;grid-row-start:2;grid-row-end:3;"
    context = dict(width=2*px, height=2*py, padding_left=px, padding_right=px, padding_top=py, padding_bottom=py,
                   shift_x=64, shift_y=64, border_left=1, border_right=1, border_top=1, border_bottom=1,
                   stroke_r=0, stroke_g=0, stroke_b=0, fill_r=255, fill_g=255, fill_b=0)
    item = dict(absolute=True, image_width=8, image_height=16, image_texels=True)
    if external:
        # No clearing break between these two left floats. The first consumes
        # 22 + 4 padding + 2 border + 5 margin, both are at the body's top.
        item.update(cb_x=-8-33, cb_y=-8, cb_width=800, cb_height=600)
    else:
        context["stack_level_zero"] = True
    w, h = 4*px+2, 4*py+2
    layers = [[64, 64, w, h, 255, 255, 0], [64, 64, w, 1, 0, 0, 0],
              [63+w, 65, 1, h-2, 0, 0, 0], [64, 63+h, w, 1, 0, 0, 0], [64, 65, 1, h-2, 0, 0, 0]]

    def query(value):
        child = dict(item, declarations=f"{area}{prop}:{value}")
        return dict(kind="reftest", property="", declarations=css, context=context, children=[child])

    def paint(at, raw=False):
        x, y = (at, 70) if inline else (67 if external else 70, at)
        if raw:
            return layers + [[x, y, 8, 16, -1, 1, 0]]
        return layers + [[x+4*col, y+row, 4, 1, *COLORS[row//8][col]] for row, col in product(range(16), range(2))]

    length = 8 if inline else 16
    # The reference block applies 0, -6 or -14px margin from the content
    # edge. The local IMCB [66,68] and original [65,69] cannot fit the
    # image. In 002 the viewport starts at 64 - 8 and ends well below
    # the subject. Cover [56,68] and move as little as possible.
    target = 66 + (2-length if last else 0)
    start = 64+item["cb_y"] if external else 65
    safe = max(start, target) if external else start
    edge = "self-end" if last else "self-start"
    actual, expected = paint(safe), paint(target)
    panel = dict(query("last baseline" if last else "baseline"), line=52-external if last else 95,
                 file=PREFIX+key+".html", reference=PREFIX+key+"-ref.html", images=[_image()],
                 float_tile=1 if last else 16, expected=[], comparison_scale=1, actual=actual,
                 expected_rectangles=expected, **pixels.compare(actual, expected))
    probes = [(query("safe "+edge), paint(safe, True)), (query("unsafe "+edge), paint(target, True))]
    if external:
        # Shift the viewport up by four: now the requested end fits.
        q = query("safe "+edge)
        q["children"][0]["cb_y"] -= 4
        probes.append((q, paint(target, True)))
    evidence = dict(rule="static-image-overflow-limit", axis="x" if inline else "y", fallback="safe "+edge,
                    original=[start, start+600 if external else 69], imcb=[start if external else 66, 68],
                    subject=length, safe=safe, unsafe=target, image_sha256=PNG_SHA,
                    spec="https://www.w3.org/TR/css-align-3/#auto-safety-position",
                    baseline="https://www.w3.org/TR/css-align-3/#baseline-values",
                    position="https://www.w3.org/TR/css-position-3/#resolving-insets",
                    issue="https://github.com/w3c/csswg-drafts/issues/11934")
    return panel, probes, evidence


def verify(grid, checks):
    if any(type(c.get("id")) is not int or type(c.get("file")) is not str for c in checks):
        return {}
    ids = Counter(c["id"] for c in checks)
    result, controls = {}, []
    for key in PIN:
        rows = [c for c in checks if c["file"] == PREFIX+key+".html"]
        if not any(c.get("status") == "failed" for c in rows) or not _pinned(grid, key):
            continue
        panel, probes, evidence = model(key)
        matches = [c for c in rows if c.get("line") == panel["line"] or c.get("float_tile") == panel["float_tile"]]
        if len(matches) != 1:
            continue
        case, = matches
        i = case["id"]
        if ids[i] != 1 or not overflow.exact(case, dict(panel, id=i)):
            continue
        controls.extend(probes)
        result[i] = evidence
    return result if overflow.run_controls(controls) else {}
