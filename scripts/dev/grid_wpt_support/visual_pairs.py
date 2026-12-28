"""Supplemental controls for visual tests without an upstream link[rel=match]."""
from hashlib import sha256
from pathlib import Path

from . import boxes, cascade, diagram, lanes_baselines, protocol, reference
from .parsing_cases import case, unsupported
from .reftest_header import caption
from .reftest_sources import fixture_input

ABSOLUTE = "abspos/absolute-positioning-grid-container-parent-002.html"
BASELINE = lanes_baselines.PREFIX + "007.html"
# These siblings are not declared WPT reftests. Never infer a match
# relationship for an arbitrary visual test from a filename alone.
PAIRS = {
    ABSOLUTE: ("8ee92c1a1b09ac619d8d2e881a8a3f2f33cafc9c0e388ec39a4bcdf9ceec00d0",
               "cc3b07a6cc9074f7ec66dea5320dc7bea45a6f94d1cf5940576e02b6aa285b2c"),
    BASELINE: ("85496f1f4f154aa80efce3859dbeb97eb80e6bc622aabdfd40dffb3394996b38",
               "71469de23b5036a2b8861bbef22e24f7137f29925e716b8f3fd5b4f340a810d3"),
}
MARGINS = {"margin-" + s for s in reference.SIDES}


def matches(name: str) -> bool:
    return name in PAIRS


def _absolute(nodes, styles, control):
    heading, first = caption(nodes, styles)
    parents = [-1, -1, 1, 2, 2 if control else 3]
    if (first != 1 or [n["parent"] for n in nodes] != parents or
            any(n["tag"] != "div" or n["text"].strip(reference.SPACE) for n in nodes[first:])):
        raise ValueError("unexpected external containing block tree")
    outer, grid, host, leaf = styles[first:]
    if (outer.keys() != {"position", "width", "height", "selected"} or outer["position"] != "relative" or
            grid.get("display") != "grid" or "position" in grid or not MARGINS <= grid.keys() or
            "position" in host or leaf.get("position") != "absolute" or
            any("background-color" not in s for s in (grid, host, leaf)) or
            leaf.keys() & set(reference.SIDES) != ({"left", "top"} if control else set()) or
            any(s.get(k) != "100%" for s in (host, leaf) for k in ("width", "height"))):
        raise ValueError("expected a static Grid item and percentage absolute child")
    # The Grid's top margin collapses through its unpadded block parent.
    # The horizontal margin shifts the Grid but not the containing block.
    offsets = {k: boxes.px(grid[k]) for k in sorted(MARGINS)}
    if min(offsets.values()) < 0:
        raise ValueError("unexpected negative outer Grid margin")
    clean = {k: v for k, v in grid.items() if k not in MARGINS}
    frame = boxes.root_box(clean, outer)
    diagram.decorate(nodes[2], clean, frame, True)
    frame.update(shift_x=offsets["margin-left"])
    item, child = boxes.dimensions(host), boxes.dimensions(leaf)
    diagram.decorate(nodes[3], host, item, False)
    diagram.decorate(nodes[4], leaf, child, False)
    child.update(cb_width=boxes.px(outer["width"]), cb_height=boxes.px(outer["height"]),
                 cb_x=-frame["shift_x"], cb_y=0)
    if not control:
        item.update(block_anchor=True, children=[child])
    row = case(nodes[2]["line"], "reftest", boxes.template(clean), context=frame,
               children=[item, child] if control else [item])
    return (heading, outer, offsets), row


def _baseline(nodes, styles, control):
    root, *leaves = styles
    if ([n["parent"] for n in nodes] != [-1, 0, 0, 0] or
            any(n["tag"] != "div" for n in nodes) or nodes[0]["text"].strip() or
            root.get("display") != ("grid" if control else "grid-lanes") or
            root.get("align-items") != "baseline" or "grid-template-rows" not in root or
            not {"width", "background-color"} <= root.keys() or
            ("grid-template-columns" in root) != control):
        raise ValueError("unexpected spanning baseline tree")
    frame = boxes.root_box(root, {})
    diagram.decorate(nodes[0], root, frame, True)
    # Retain the authored margin in both live trees, including all ink
    # above the frame. A stacking-only negative margin translation would
    # incorrectly remove this item from baseline sizing in the row axis.
    if not control:
        frame.update(grid_profile=1, lane_tree=True)
    items = []
    for node, style in zip(nodes[1:], leaves, strict=True):
        if (node["text"].strip(reference.SPACE) != "É" or style.get("font-family") != "Ahem" or
                not {"font-size", "background-color", "width", "grid-row-start"} <= style.keys() or
                style.get("font-size") != style.get("line-height") or
                style.keys() - lanes_baselines.ITEM - {"selected", "margin-top"}):
            raise ValueError("expected one Ahem accent per baseline item")
        child = boxes.dimensions(style) | boxes.text_run("É", style)
        child.update(ahem_accent=1)
        diagram.put_color(child, "glyph", (0, 0, 0))
        diagram.put_color(child, "fill", reference.color(style["background-color"]))
        items.append(child)
    return case(nodes[0]["line"], "reftest", boxes.template(root), context=frame, children=items)


def _pair(docs, styles, ref, lanes):
    if any(not css or len(css) != len(doc["nodes"]) or doc["images"]
           for doc, css in zip(docs, styles, strict=True)):
        raise ValueError("missing visual cascade or unexpected image")
    rows, hosts = [], []
    for control, (doc, css) in enumerate(zip(docs, styles, strict=True)):
        root, *children = css
        shell = root.get("wrapper")
        clean = [{k: v for k, v in root.items() if k != "wrapper"}, *children]
        if lanes:
            if not shell or len(shell) != 2 or shell[0] or shell[1].keys() != {"margin-top"}:
                raise ValueError("unexpected visual baseline margins")
            row = _baseline(doc["nodes"], clean, control)
            row["context"].update(shift_x=8, shift_y=boxes.px(shell[1]["margin-top"]))
            hosts.append(shell)
        else:
            if shell != [{}, {}]:
                raise ValueError("unexpected visual positioning margins")
            host, row = _absolute(doc["nodes"], clean, control)
            hosts.append(host)
        rows.append(row)
    trial, target = rows
    if hosts[0] != hosts[1] or protocol.request(0, trial) == protocol.request(0, target):
        raise ValueError("different visual hosts or identical requests")
    return trial | dict(reference_case=target, reference=ref)


def cases(grid: Path, name: str, browser) -> list[dict]:
    if not matches(name):
        raise ValueError("unknown supplemental visual pair")
    ref = name.removesuffix(".html") + "-ref.html"
    lanes = name == BASELINE
    try:
        for path, digest in zip((name, ref), PAIRS[name], strict=True):
            if sha256((grid / path).read_bytes()).hexdigest() != digest:
                raise ValueError("unreviewed supplemental visual source or control")
        if browser is None:
            raise ValueError("needs Chromium for CSS cascade; use --browser")
        docs = [fixture_input(path, grid, lanes) for path in (name, ref)]
        row = _pair(docs, cascade.computed_styles(docs, browser), ref, lanes)
    except (ValueError, OSError) as error:
        row = unsupported(1, str(error))
    return [row | dict(visual_comparison="supplemental sibling reference")]
