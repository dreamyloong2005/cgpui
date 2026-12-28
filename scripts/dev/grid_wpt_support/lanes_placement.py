"""Single-frame native placement diagrams with independent stacked references."""
import re

from . import boxes, diagram, lanes_diagram, lanes_placement_names, lanes_placement_stacks, lanes_placement_text
from . import lanes_item_panels, lanes_placement_strips, lanes_placement_tolerance
from . import lanes_alignment_content, lanes_alignment_positioned, lanes_track_images, lanes_track_panels
from . import lanes_alignment_sizes as sizes, lanes_alignment_reverse, lanes_alignment_controls
from . import lanes_gap, lanes_overflow, lanes_roots, lanes_reverse
from . import lanes_nested_scroll, lanes_order
from .reftest_header import DiagramFixture, caption, stylesheet
from .reftest_build import build

PATH = re.compile(r"grid-lanes/item-placement/(?:"
                  r"(?:column|row)-negative-margin-00[24]|"
                  r"fit-tolerance/(?:(?:column|row)-fit-tolerance-infinite|fit-tolerance-percentage-intrinsic-column-001)|"
                  r"dense-packing/(?:column-dense-packing-(?:00[12]|multi-span-01[02])|"
                  r"row-dense-packing-(?:002|multi-span-00[123])|"
                  r"(?:column|row)-fill-reverse-dense-packing-(?:in)?definite-size-001\.tentative))\.html")
NO_SOURCE = "grid-lanes/item-placement/grid-lanes-item-placement-008.html"


class MissingImage(DiagramFixture):
    def replaced(self, tag, data, safe):
        if tag != "img" or data.keys() != {"width", "height"} or not all(
                re.fullmatch("[1-9][0-9]{0,3}", v) for v in data.values()):
            raise ValueError("expected a source-less image with integer hints")
        safe.update(data)
        return None


def source(path, grid):
    f = MissingImage(path, grid)
    if (f.stack or f.special or f.executable or f.loose_text or any(f.document_attrs.values()) or
            [n["tag"] for n in f.nodes] != ["grid", "img"] or f.nodes[1]["parent"] != 0):
        raise ValueError("unexpected source-less image document")
    del f.nodes[1]["image"]  # No underlying resource or pixel data.
    return dict(nodes=f.nodes, css=stylesheet(f.css), check_wrapper=True, selector="*", images={})


def _placeholder(nodes, styles, lane):
    root, image = styles
    hints = nodes[1]["attrs"]
    if (root.get("display") != ("inline-grid-lanes" if lane else "inline-grid") or
            image.keys() != {"width", "overflow-x", "overflow-y", "aspect-ratio", "background-color", "selected"}
            or any(image["overflow-" + axis] != "clip" for axis in "xy") or image["width"] != "100%"
            or image["aspect-ratio"] != f'auto {hints["width"]} / {hints["height"]}'
            or any(n["text"].strip() for n in nodes)):
        raise ValueError("ambiguous image sizing")
    # There is no resource to paint; the HTML attributes supply only a
    # fallback ratio. Keep the real background, percentage and auto-repeat.
    css = {k: v for k, v in image.items() if not k.startswith("overflow-")}
    if not lane:
        return diagram.request(nodes, [root, css], 0)
    row = lanes_diagram.request(nodes, [root, {"selected": True}], 0, False)
    box = boxes.dimensions(css)
    diagram.decorate(nodes[1], css, box, False)
    row["children"] = [box | {"missing_image": True}]
    return row


def document(styles, path):
    """An explicit leading body margin replaces just the UA left margin."""
    root, body = styles[0].get("wrapper", [{}, {}])
    if path.replace("-ref.html", ".html") == lanes_placement_text.HIDDEN.replace("-ref.html", ".html"):
        # The reference uses the default white canvas.
        for style in (root, body):
            if style.get("background-color") == "rgb(255, 255, 255)":
                del style["background-color"]
    elif (path.endswith(("row-negative-margin-002.html", "row-negative-margin-002-ref.html"))
          and not root and body == {"margin-left": "40px"}):
        styles[0]["wrapper"] = [{}, {}]
    elif (path.endswith(("row-negative-margin-003.html", "row-negative-margin-003-ref.html"))
          and root == body and root.get("padding-left") == "20px"):
        styles[0]["wrapper"] = [{k: v for k, v in root.items() if k != "padding-left"}]*2


def _frame(nodes, styles, leading):
    styles = [dict(s) for s in styles]
    header, first = caption(nodes, styles)
    root = styles[first]
    if root.get("display", "").startswith("inline-"):
        if header or root.pop("vertical-align", "") != "top":
            raise ValueError("unsupported inline placement context")
    edges = tuple(boxes.px(root.get("margin-" + s, "0px")) for s in ("left", "top"))
    if "width" not in root and (edges[0] or leading):
        parent = {"width": f"{792-leading}px"} if leading else {}
        root["width"] = f'{boxes.root_box(root, parent)["width"]:g}px'
    root.pop("margin-top", None)
    root.pop("margin-left", None)
    for style in styles[first:]:
        # WPT's Ahem font has .8em ascent, .2em descent and no line gap.
        if style.get("font-family") == "Ahem" and "font-size" in style:
            style.setdefault("line-height", style["font-size"])
    return styles, first, edges


def matches(name):
    paths = (PATH, lanes_roots.EMPTY, lanes_overflow.PATH, lanes_item_panels.PATH,
             lanes_reverse.PATH, lanes_placement_names.PATH, lanes_placement_text.PATH,
             lanes_placement_tolerance.PATH, lanes_placement_strips.PATH, lanes_track_images.PATH,
             lanes_track_panels.CUSTOM, lanes_track_panels.ROWS, lanes_alignment_positioned.PATH,
             lanes_alignment_content.PATH, lanes_alignment_reverse.PATH, lanes_alignment_controls.PATH, lanes_gap.PATH)
    return (name in (NO_SOURCE, lanes_track_panels.RESIZE, lanes_track_panels.FLEX, sizes.CONTAIN, sizes.RATIO,
                     sizes.STRETCH, lanes_roots.PANELS, lanes_roots.SVG, lanes_order.NAME, lanes_nested_scroll.NAME)
            or any(p.fullmatch(name) for p in paths))


def requests(test, styles, ref, ref_styles, name, path, wrapper, flush):
    if path in (lanes_order.NAME, lanes_nested_scroll.NAME):
        host = lanes_order if path == lanes_order.NAME else lanes_nested_scroll
        return host.requests(test, styles, ref, ref_styles, name, flush)
    if lanes_reverse.PATH.fullmatch(path):
        return lanes_reverse.requests(test, styles, ref, ref_styles, name, flush)
    if lanes_roots.EMPTY.fullmatch(path) or path in (lanes_roots.PANELS, lanes_roots.SVG):
        return lanes_roots.requests(test, styles, ref, ref_styles, name, path, flush)
    if lanes_overflow.PATH.fullmatch(path):
        return lanes_overflow.requests(test, styles, ref, ref_styles, name)
    if lanes_gap.PATH.fullmatch(path):
        return lanes_gap.requests(test, styles, ref, ref_styles, name, flush)
    if lanes_alignment_controls.PATH.fullmatch(path):
        return lanes_alignment_controls.requests(test, styles, ref, ref_styles, name, "/column-" in path, flush)
    if lanes_alignment_reverse.PATH.fullmatch(path):
        return lanes_alignment_reverse.requests(test, styles, ref, ref_styles, name, flush)
    if path in (sizes.CONTAIN, sizes.RATIO, sizes.STRETCH):
        return sizes.requests(test, styles, ref, ref_styles, name, path, flush)
    if lanes_alignment_content.PATH.fullmatch(path):
        return lanes_alignment_content.requests(test, styles, ref, ref_styles, name, flush)
    if lanes_alignment_positioned.PATH.fullmatch(path):
        return lanes_alignment_positioned.requests(test, styles, ref, ref_styles, name, flush)
    if lanes_item_panels.PATH.fullmatch(path):
        return lanes_item_panels.requests(test, styles, ref, ref_styles, name, path, flush)
    if lanes_placement_strips.PATH.fullmatch(path):
        if flush is not True:
            raise ValueError("unexpected placement strip margin")
        return lanes_placement_strips.requests(test, styles, ref, ref_styles, name)
    if lanes_placement_names.PATH.fullmatch(path):
        if flush is not True:
            raise ValueError("unexpected named placement margin")
        return lanes_placement_names.requests(test, styles, ref, ref_styles, name)
    if flush is not (name == lanes_placement_text.HIDDEN):
        raise ValueError("unexpected lane placement margin")
    if lanes_track_images.PATH.fullmatch(path):
        return [lanes_track_images.pair(test, styles, ref, ref_styles, name)]
    if lanes_track_panels.ROWS.fullmatch(path) or path in (lanes_track_panels.RESIZE, lanes_track_panels.FLEX):
        return lanes_track_panels.requests(test, styles, ref, ref_styles, name, path)
    if path == NO_SOURCE:
        row = _placeholder(test, styles, True)
        return [row | dict(reference=name, reference_case=_placeholder(ref, ref_styles, False))]
    if lanes_placement_tolerance.PATH.fullmatch(path):
        return lanes_placement_tolerance.requests(test, styles, ref, ref_styles, name)
    if lanes_placement_text.PATH.fullmatch(path):
        return [lanes_placement_text.pair(test, styles, ref, ref_styles, name)]
    return [pair(test, styles, ref, ref_styles, name, wrapper)]


def pair(test, styles, ref, ref_styles, name, wrapper):
    leading = 40 if wrapper == [{}, {"margin-left": "40px"}] else 0
    styles, start, margins = _frame(test, styles, leading)
    ref_styles, first, other = _frame(ref, ref_styles, leading)
    if margins != other or any(m < 0 or m > 100 or m % 1 for m in margins):
        raise ValueError("unmatched placement frame origins")
    clipped = []
    for index, item in enumerate(ref_styles[first+1:]):
        if (item.get("overflow-x") == item.get("overflow-y") == "hidden" and "width" in item and
                item.get("font-family") == "Ahem" and ref_styles[ref[index+first+1]["parent"]].get("display") == "flex"):
            clipped.append(index)
            del item["overflow-x"], item["overflow-y"]
    lanes_placement_stacks.lower(ref, ref_styles, first)
    case = build(test, styles, ref, ref_styles, name, lanes=True)
    target = [node for child in case["reference_case"]["children"] for node in (child, *child.get("children", []))]
    for index in clipped:
        target[index].update(hidden=True, scrollable_x=True, scrollable_y=True, clip_word=True)
    # Keep overflow from signed margins inside the sampling surface on
    # both sides, including the area above the shared caption baseline.
    top = max([margins[1], *(-boxes.px(s.get("margin-top", "0px")) for s in styles[start+1:]+ref_styles[first+1:])])
    for entry in (case, case["reference_case"]):
        entry["context"].update(shift_x=margins[0] + leading, shift_y=top)
    return case
