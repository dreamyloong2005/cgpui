"""Orthogonal lane items, intrinsic reference lines, and reviewed width reads."""
from hashlib import sha256
import re

from . import boxes, diagram, glyph_paint, lanes_diagram, lanes_placement_stacks
from .reftest_header import DiagramFixture, caption, stylesheet

GROUP = "grid-lanes/grid-placement/"
RESIZE = "grid-lanes/item-placement/grid-lanes-rows-with-grid-width-changed.html"
HIDDEN = "grid-lanes/item-placement/row-auto-placement-min-content-ref.html"
HASHES = {
    HIDDEN: "485894bfc2677bdd0e73c645bef08d0506a68b47c7885ec7cfaa9fcf04a5ebbe",
    RESIZE: "e1cfc663f1b528ad85c27ff2811e6bd079a5c281940a312e04686944a958f60f",
    GROUP + "row-explicit-placement-005-ref.html": "b675ea3935ee69289156641d985c14ece4a920cc147a82950d968c25a50396bb",
    GROUP + "row-explicit-placement-007-ref.html": "d8bddaa3f0452fdf30d0e83e0cb28c83d011577184cbc9b9562f7a294c31836b",
}
PATH = re.compile(r"grid-lanes/(?:grid-placement/(?:column-explicit-placement-00[23]|"
                  r"row-explicit-placement-00(?:[567]\.tentative|8))|item-placement/"
                  r"(?:column-auto-placement-001|grid-lanes-rows-with-grid-width-changed|"
                  r"(?:column|row)-negative-margin-003|row-auto-placement-min-content))\.html")


def source(path, grid):
    # Neither JS nor browser geometry is used. Width programs are replayed
    # on the corresponding native tree after its first layout.
    if sha256(path.read_bytes()).hexdigest() != HASHES.get(path.relative_to(grid).as_posix()):
        raise ValueError("unreviewed lane placement mutation")
    fixture = DiagramFixture(path, grid)
    if fixture.stack or fixture.special or fixture.loose_text or not fixture.executable:
        raise ValueError("unexpected lane placement script")
    return dict(selector="*", css=stylesheet(fixture.css), nodes=fixture.nodes, check_wrapper=True, images={})


def _flex(nodes, styles, first):
    root = styles[first]
    for i in range(first+1, len(styles)):
        style = styles[i]
        if style.get("display") != "flex":
            continue
        direction = style.pop("flex-direction", "row")
        column = direction == "column"
        intrinsic = (root.get("grid-template-columns") == "auto auto auto" and
                     root.get("height") == "200px" and root.get("grid-auto-rows", "auto") == "auto")
        if (nodes[i]["parent"] != first or nodes[i]["text"].strip()
                or direction not in ("row", "column")
                or style.keys() - {"display", "selected", "column-gap", "row-gap", "width", "grid-row-start",
                                    "grid-column-start"}
                or (column and not intrinsic and ("height" in root or root.get("align-items") != "start"
                                or root.get("grid-template-columns") != "100px 100px 100px"))
                or not column and (style.get("width") != "max-content" or
                                   root.get("grid-template-rows") != "repeat(3, 100px)")):
            raise ValueError("ambiguous intrinsic reference line")
        # No main-axis shrink: columns expand with their content and
        # rows explicitly request their max-content width.
        line = [s for j, s in enumerate(styles) if nodes[j]["parent"] == i]
        if not line or (intrinsic and any(s.get("height") != "max-content" for s in line)):
            raise ValueError("empty intrinsic line")
        style["display"] = "grid"
        style["grid-template-" + ("rows" if column else "columns")] = " ".join(["max-content"] * len(line))
        style["grid-template-" + ("columns" if column else "rows")] = "auto" if intrinsic else "minmax(0px, 1fr)"
        for item in line:
            for key in lanes_placement_stacks.PLACEMENT:
                item.pop(key, None)
            lanes_placement_stacks._translation(item)


def _native(test, styles, start):
    # Run ordinary horizontal and orthogonal labels through the same
    # native track algorithm, with their own word-wrap measurements.
    css = [dict(s) for s in styles]
    vertical = [i for i in range(start+1, len(css)) if "writing-mode" in css[i]]
    for i in vertical:
        del css[i]["writing-mode"]
    case = lanes_diagram.request(test, css, start, False)
    if vertical and any(styles[i].keys() & {"height", "width"} for i in vertical):
        case["context"]["lane_flow"] = True
    for i in vertical:
        item = glyph_paint.vertical_leaf(test[i], styles[i], {"display": "grid"})
        if item is None or any(not (styles[i][k].endswith("px") or styles[i][k] == "max-content")
                               for k in styles[i].keys() & {"height", "width"}):
            raise ValueError("unsupported constrained vertical label")
        diagram.decorate(test[i], styles[i], item, False)
        case["children"][i-start-1] = item
    return case


def _visible(nodes, styles):
    # The pinned script looks up a nonexistent gray-bg element and
    # throws on its first style access, before any mutation. The trailing
    # hidden measurement grid cannot paint or move the preceding grid.
    if (len(nodes) != 15 or any(n["attrs"].get("id") == "gray-bg" for n in nodes)
            or nodes[8]["parent"] != -1 or any(s.get("visibility") != "hidden" for s in styles[8:])):
        raise ValueError("unreviewed visibility measurement")
    for n in (4, 6):
        if nodes[n+1]["parent"] != n or nodes[n]["text"].strip():
            raise ValueError("expected a single reference block")
        styles[n] = dict(styles[n], display="grid")
    return nodes[:8], styles[:8]


def _negative(nodes, css, first, rows):
    # The reference wraps each track in a BFC or an unshrinkable row.
    # Its first child can have a zero outer advance with negative margins.
    for i, s in enumerate(css):
        if nodes[i]["parent"] != first:
            continue
        if s.pop("display", "block") not in ("block", "flex"):
            raise ValueError("unexpected negative margin wrapper")
        s["display"] = "grid"
        if rows:
            s.update({"grid-auto-flow": "column", "grid-auto-columns": "max-content",
                      "grid-template-rows": "minmax(0px,1fr)", "justify-content": "start"})
        else:
            s.update({"grid-auto-rows": "max-content", "grid-template-columns": "minmax(0px,1fr)",
                      "align-content": "start"})
    for s in css[first+1:]:
        if s.get("position") == "relative" and "writing-mode" in s:
            if s.keys() & {"top", "left", "bottom", "right"}:
                raise ValueError("unexpected relative shift")
            # No inset; restore the positioned paint phase after building.
            del s["position"]


def pair(test, styles, ref, css, name):
    styles, css = [dict(s) for s in styles], [dict(s) for s in css]
    if name == HIDDEN:
        ref, css = _visible(ref, css)
    a, start = caption(test, styles)
    b, first = caption(ref, css)
    if a != b or styles[start].get("display") != "grid-lanes" or css[first].get("display") != "grid":
        raise ValueError("different text placement wrappers")
    if name == RESIZE.replace(".html", "-ref.html"):
        for group in (styles, css):
            if len(group) != 3 or any(item.get("font-family") != "Ahem" or "font-size" not in item for item in group):
                raise ValueError("expected two Ahem leaves")
            for item in group:
                item.setdefault("line-height", item["font-size"])
    positioned = []
    rows = name.endswith("row-negative-margin-003-ref.html")
    if name.endswith("negative-margin-003-ref.html"):
        positioned = [i for i, s in enumerate(css[first+1:]) if s.get("position") == "relative"]
        _negative(ref, css, first, rows)
        if rows:
            styles[start]["width"] = css[first]["width"] = "744px"
    else:
        _flex(ref, css, first)
    case = _native(test, styles, start)
    target = diagram.request(ref, css, first, flush=name == HIDDEN)
    if rows:
        for row in (case, target):
            row["context"].update(shift_x=40)
    if positioned:
        all_boxes = [b for parent in target["children"] for b in (parent, *parent["children"])]
        for i in positioned:
            all_boxes[i]["stack_level_zero"] = True
    if name == HIDDEN:
        case["reference_script"] = "missing gray-bg target; callback throws before writing"
    elif name in HASHES:
        target["property"] = "follow-first-item"
    elif name == RESIZE.replace(".html", "-ref.html"):
        case.update(property="lane-width-update", to="1%")
    return case | dict(reference=name, reference_case=target, backdrop=[])
