"""Automatic iframe flex basis vs. independent left-floating percentages."""
from .geometry_boxes import native_box, pixels
from .reference_blocks import BODY_WIDTH
from .reference_pixels import compare_ink
from .square_boxes import color


def _panel(doc, tag):
    caption, container, a, b = doc.nodes
    if (doc.ahem or caption["tag"] != "p" or caption["parent"] != -1 or container["tag"] != "div" or
            container["parent"] != -1 or any(n["parent"] != 1 or n["tag"] != tag for n in (a, b)) or
            any(n["text"].strip() for n in (container, a, b))):
        raise ValueError("expected a caption and one pair of empty items")
    return caption["text"].strip()


def build(test, target, styles, ref):
    if (not _panel(test, "iframe") or _panel(test, "iframe") != _panel(target, "div") or
            styles[0] != ref[0] or styles[0]["wrapper"] != [{}, {}]):
        raise ValueError("caption or containing block changed")
    if (styles[1].get("display") != "flex" or ref[1].keys() - {"height", "selected"} or
            styles[1].keys() - {"display", "height", "selected"}):
        raise ValueError("unexpected frame panels")
    root = native_box(test.nodes[1], styles[1], {}, True)
    root.update(available_width=BODY_WIDTH, children=[])
    colors, expected, x = [], [], 0
    for n, css in zip(test.nodes[2:], styles[2:], strict=True):
        if css.keys() - {"overflow-x", "overflow-y", "flex-grow", "background-color", "selected"}:
            raise ValueError("not an intrinsic size iframe")
        # Default sizing of a replaced element with no intrinsic dimensions
        # or ratio. The same no-ratio flag is used for an empty SVG viewport.
        image = dict(svg_no_ratio=True, image_width=300, image_height=150)
        root["children"].append(native_box(dict(n, image=image), css, styles[1], False))
        colors.append(color(css["background-color"]))
    for css in ref[2:]:
        if (css.keys() - {"width", "height", "background-color", "float", "selected"} or
                css.get("float") != "left" or not css["width"].endswith("%")):
            raise ValueError("invalid control float")
        w = BODY_WIDTH * float(css["width"][:-1]) / 100
        if w <= 0 or x+w > BODY_WIDTH:
            raise ValueError("reference float wraps")
        expected.append([x, 0, w, pixels(css["height"]), color(css["background-color"])])
        x += w
    return dict(boxes=[root], colors=colors, expected=expected, surface=dict(document_item="iframe"))


def compare(case, results):
    (outer, *items), = results
    ink = [[*rect, c] for rect, c in zip(items, case["colors"], strict=True)]
    return dict(compare_ink(case, ink), bounds=outer)
