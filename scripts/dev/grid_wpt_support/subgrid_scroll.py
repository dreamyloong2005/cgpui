"""Two native subgrid scroll hosts: wrapped text and sticky scrollIntoView."""
from hashlib import sha256

from . import boxes, cascade, diagram, protocol, reference, viewport
from .parsing_cases import case
from .reftest_header import DiagramFixture, stylesheet

PADDING = "subgrid/subgrid-scroller-auto-height-padding.html"
STICKY = "subgrid/sticky-subgrid-item.html"
SCRIPT = "644d0421c81da9f12190a8e1bb541b1f7fe45fa3004aaa55a146fb1357024743"
BASE = "grid-lanes/subgrid/grid-subgridded-to-grid-lanes/"
LANE_STICKY = BASE + "subgrid-sticky-item.html"
LANE_PADDING = {BASE + k + "-subgrid-scroller-padding-001.html" for k in ("row", "column")}


def _read(path, grid):
    sticky = path in (STICKY, LANE_STICKY)
    digest = "7433c4beecf45eac27aeaabc6b4dc1ae9193e94ec16056dab262e64c3a6cef2b" if path == LANE_STICKY else SCRIPT
    if sticky and sha256((grid/path).read_bytes()).hexdigest() != digest:
        raise ValueError("unreviewed sticky scrollIntoView script")
    f = DiagramFixture(grid/path, grid)
    if (f.special or f.stack or f.loose_text or any(f.document_attrs.values())
            or f.executable != sticky or len(f.scripts) != int(sticky) or any("image" in n for n in f.nodes)):
        raise ValueError("unexpected scrolling subgrid document")
    css = "\n".join(f.css)
    if sticky:
        # The test reserves no viewport gutter; the independent block
        # reference fits the viewport without producing one.
        css = css.replace(":root { scrollbar-width: none }", "")
    return dict(selector="*", nodes=f.nodes, css=stylesheet([css]), check_wrapper=True,
                lanes=path.startswith(BASE))


def _wrapped(nodes, styles, subgrid, axis="row"):
    if (len(nodes) != 5 or [n["tag"] for n in nodes] != ["div"]*4+["p"] or
            [n["parent"] for n in nodes] != [-1, 0, 1, 2, 1] or
            any(n["text"].strip(reference.SPACE) for n in nodes[:3])):
        raise ValueError("unsupported wrapping subgrid")
    root, box, item, leaf, footer = styles
    track = "grid-template-" + axis + "s"
    first = "grid-" + axis + "-start"
    if (root.get("display") not in ("grid", "inline-grid") or box.get("display") != "grid" or
            box.get(track) != ("subgrid" if subgrid else "auto auto") or
            any(box.get("overflow-"+axis) != "hidden" for axis in "xy") or
            item != {first: "1", "line-height": "24px", "selected": True} or
            leaf != {"line-height": "24px", "selected": True} or not nodes[3]["text"].strip() or
            not nodes[4]["text"].strip() or footer.get(first) != "2"):
        raise ValueError("unknown scrollable text item")
    # A sole undecorated block with identical line-height establishes
    # the very same line boxes in its otherwise empty parent.
    tree = [nodes[0], nodes[1], dict(nodes[2], text=nodes[3]["text"]), nodes[4]]
    clipped = {k:v for k,v in box.items() if k not in ("overflow-x", "overflow-y")}
    row = diagram.request(tree, [root, clipped, item, footer], 0)
    row["children"][0].update(hidden=True, scrollable_x=True, scrollable_y=True)
    return row


def _scroll(nodes, styles):
    if (len(nodes) != 4 or [n["parent"] for n in nodes] != [-1,0,1,0] or
            any(n["tag"] != "div" or n["text"].strip(reference.SPACE)
                for n in [nodes[0], nodes[1], nodes[3]]) or
            nodes[2]["text"].strip() != "This should not be visible." or nodes[3]["attrs"].get("id") != "target"
            or styles[2].get("position") != "sticky" or styles[1] != styles[3] or
            styles[1].get("grid-template-columns") != "subgrid" or
            styles[0].get("margin-bottom") != "600px"):
        raise ValueError("unexpected sticky scroll reference")
    options = dict(view_width=800, view_height=600)
    # Preserve layout and stacking through the relative-position adapter;
    # the sticky placement overrides the ordinary offset in native Grid.
    root = {k:v for k,v in styles[0].items() if k != "margin-bottom"}
    styles = [root, styles[1], dict(styles[2], position="relative"), styles[3]]
    row = diagram.request(nodes, styles, 0, flush=True)
    leaf = row["children"][0]["children"][0]
    leaf.update(sticky_width=800, sticky_height=600)
    row["context"].update(options, margin_after=600)
    row["property"] = "sticky-scroll"
    return row


def _sticky(nodes, styles, ref, css):
    if (len(ref) != 1 or ref[0]["tag"] != "div" or ref[0]["text"].strip(reference.SPACE) or
            css[0].keys() - reference.BORDER - {"height", "selected"} or
            not {"height", "selected"} <= css[0].keys()):
        raise ValueError("unexpected sticky block")
    row = _scroll(nodes, styles)
    # A regular StyledElement (unlike the Grid root) counts its border in
    # padding when computing the preferred outer box.
    block = boxes.dimensions(css[0]) | dict(view_width=800, view_height=600)
    diagram.decorate(ref[0], css[0], block, False)
    return row, case(ref[0]["line"], "reftest", property="sticky-block", context=block)


def pair(grid, name, ref, browser):
    inputs = [_read(p, grid) for p in (name, ref)]
    styles = cascade.computed_styles(inputs, browser)
    if any(viewport.origin(s, diagram=True) is not (name in (STICKY, LANE_STICKY)) for s in styles):
        raise ValueError("unexpected subgrid scroll origin")
    if name in LANE_PADDING or name == LANE_STICKY:
        root = styles[0][0]
        display = root.get("display", "")
        regular = display.removesuffix("-lanes")
        if display not in ("grid-lanes", "inline-grid-lanes") or styles[1][0].get("display") != regular:
            raise ValueError("unexpected subgrid scroll pair")
        styles[0][0] = dict(root, display=regular)
        if name == LANE_STICKY:
            a, b = [_scroll(f["nodes"], s) for f, s in zip(inputs, styles, strict=True)]
        else:
            axis = name.removeprefix(BASE).split("-")[0]
            a, b = [_wrapped(f["nodes"], s, True, axis) for f, s in zip(inputs, styles, strict=True)]
        a["declarations"] = boxes.template(root)
        a["context"].update(grid_profile=1, lane_tree=True)
    elif name == PADDING:
        a, b = [_wrapped(f["nodes"], s, i == 0) for i, (f,s) in enumerate(zip(inputs, styles, strict=True))]
    else:
        a, b = _sticky(inputs[0]["nodes"], styles[0], inputs[1]["nodes"], styles[1])
    if protocol.request(0, a) == protocol.request(0, b):
        raise ValueError("expected distinct scroll requests")
    return a | dict(reference=ref, reference_case=b)
