"""Native paired track-size snapshots, including invisible Ahem text and dashed borders."""
from hashlib import sha256
import re

from . import boxes, diagram, lanes_position, reference
from .reftest_header import DiagramFixture, caption, stylesheet

PREFIX = "grid-lanes/track-sizing/grid-lanes-"
CUSTOM = re.compile(PREFIX + r"track-sizing-(?:explicit-block|overflow-(?:left|right)-side|span-row)\.html")
RESIZE = PREFIX+"track-sizing-check-grid-height-on-resize.html"
HASH = "4fb11afd87450657b6072b3d290aefe0460b4b47949ca1f1d79394c83981aa60"
FLEX = PREFIX+"within-flexbox-indefinite-001.html"
ROWS = re.compile(PREFIX + r"(?:flex-sizing-rows-min-max-height-001|percentage-rows-indefinite-height-00[12])\.html")
FONT = {"font-family": "Ahem", "font-size": "25px", "line-height": "25px", "color": "rgba(0, 0, 0, 0)"}
MARGINS = {"margin-"+s for s in reference.SIDES}
PADDING = {"padding-"+s for s in reference.SIDES}
FRAME = MARGINS | PADDING | reference.BORDER | FONT.keys() | {
    "width", "height", "min-height", "max-height", "position", "float", "display", "selected",
    "grid-template-rows", "row-gap", "fit-tolerance", "grid-auto-flow", "background-color",
    "justify-content", "justify-items"}


class TrackFixture(DiagramFixture):
    tags = DiagramFixture.tags | {"item1", "item2", "box1", "box2", "box3", "box4"}


def source(path, grid):
    dynamic = path.relative_to(grid).as_posix() == RESIZE
    if dynamic and sha256(path.read_bytes()).hexdigest() != HASH:
        raise ValueError("unreviewed track sizing script")
    f = TrackFixture(path, grid)
    if (f.stack or f.special or f.executable != dynamic or f.loose_text or
            (not dynamic and any(f.document_attrs.values()))):
        raise ValueError("unexpected custom track sizing document")
    return dict(nodes=f.nodes, css=stylesheet(f.css), check_wrapper=True, selector="*", images={})


def _rows(nodes, styles, lane):
    roots = [i for i, n in enumerate(nodes) if n["parent"] == -1]
    if len(roots) not in (2, 3, 4) or roots[0] != 0:
        raise ValueError("unexpected number of row sizing hosts")
    for i, end in zip(roots, [*roots[1:], len(nodes)], strict=True):
        root = styles[i]
        if (nodes[i]["tag"] != "div" or nodes[i]["text"].strip() or root.keys() - FRAME or
                root.get("display") != ("grid-lanes" if lane else "grid") or
                root.get("fit-tolerance") != ("0px" if lane else None) or
                root.get("grid-auto-flow") != (None if lane else "column")):
            raise ValueError("unexpected row sizing host")
        if "float" in root:
            if (root["float"] != "left" or any(root.get(k) != "3px" for k in MARGINS) or
                    root["width"] != "50px" or any(root.get(k) != "2px" for k in PADDING) or
                    any(root.get(f"border-{side}-width") != "5px" for side in reference.SIDES)):
                raise ValueError("unsupported floated row sizing frame")
        elif (any(root.get(k) != v for k, v in FONT.items()) or
              root.get("margin-bottom") not in ("20px", "40px")):
            raise ValueError("unexpected invisible heading")
        css = {k: v for k, v in root.items() if k not in MARGINS | {"float"}}
        row = lanes_position.root_case(nodes[i], css)
        if lane:
            row["context"]["native_lane_frame"] = True
            row["declarations"] += ";fit-tolerance:0px"
        # min/max refer to the content box. The style host needs their
        # border-box equivalents; it never sees the match file's sizes.
        for limit in ("min_height", "max_height"):
            if limit in row["context"]:
                row["context"][limit] += sum(row["context"].get("border_"+s, 0) for s in ("top", "bottom"))
        signature = [{k: v for k, v in root.items() if k not in
                      {"display", "grid-auto-flow", "fit-tolerance", "justify-content", "justify-items"}}]
        j = i+1
        while j < end:
            node, item = nodes[j], styles[j]
            if (node["parent"] != i or node["tag"] != "div" or "background-color" not in item or
                    item.get("width") not in (None, "100%") or item.keys() - FONT.keys() -
                    {"width", "selected", "background-color", "grid-row-start", "grid-row-end"} -
                    {"border-"+s+"-color" for s in reference.SIDES}):
                raise ValueError("unexpected row sizing item")
            signature.append((node["text"], {k: v for k, v in item.items() if k != "width"}))
            child = boxes.dimensions(item)
            if text := node["text"].strip():
                if text not in ("X", "X\0X") or any(item.get(k) != v for k, v in FONT.items()):
                    raise ValueError("unsupported invisible Ahem run")
                if "\0" in text:
                    if (j+1 >= end or nodes[j+1]["tag"] != "br" or nodes[j+1]["parent"] != j or
                            styles[j+1].get("display") != "inline"):
                        raise ValueError("expected a single forced break")
                    signature.append(styles[j+1])
                    j += 1
                # Each unbreakable line is a single Ahem cell. The
                # invisible forced break contributes a second line box.
                child.update(min_content=25, max_content=25, line_height=25*(text.count("\0")+1))
            row["children"].append(child)
            j += 1
        yield row, signature


def _resize(nodes, styles, lane):
    if ([n["parent"] for n in nodes] != [-1, 0, 0] or [n["text"].strip() for n in nodes] != ["", "1", "2"]
            or styles[0]["display"] != ("inline-grid-lanes" if lane else "inline-grid") or
            any(s.keys() != {"background-color", "width", "height", "selected"} for s in styles[1:])):
        raise ValueError("unexpected custom reflow tree")
    root = styles[0]
    context = boxes.root_box(root, {})
    diagram.decorate(nodes[0], root, context, True)
    if lane:
        context.update(grid_profile=1, next_width=300, next_height=125, native_lane_frame=True)
    from .parsing_cases import case
    return case(nodes[0]["line"], "reftest", boxes.template(root), context=context,
                property="lane-position" if lane else "lane-position-grid",
                children=[boxes.dimensions(s) for s in styles[1:]], to="resize-first" if lane else "")


def _flex(nodes, styles, ref, css, name):
    head, i = caption(nodes, styles)
    other, j = caption(ref, css)
    if (head != other or [n["parent"] for n in nodes[i:]] != [-1, i, i+1] or
            any(n["tag"] != "div" or n["text"].strip() for n in nodes[i:]) or
            styles[i] != {"display": "flex", "width": "100px", "min-height": "100px",
                          "flex-direction": "column", "selected": True}):
        raise ValueError("unexpected column flex container")
    root, item = styles[i+1:]
    if (root.get("display") != "grid-lanes" or root.get("flex-grow") != "1" or
            root.get("flex-basis") != "0%" or root.get("fit-tolerance") != "0px" or
            item.keys() != {"width", "background-color", "selected"} or item["width"] != "100%"):
        raise ValueError("expected one growing lane container")
    frame = {k: v for k, v in root.items() if k not in {"flex-basis", "flex-grow", "fit-tolerance"}}
    row = lanes_position.root_case(nodes[i+1], frame, styles[i])
    row["context"].update(native_lane_frame=True, flex_minimum=boxes.px(styles[i]["min-height"]))
    diagram.decorate(nodes[i+1], frame, row["context"], True)
    child = boxes.dimensions(item)
    diagram.decorate(nodes[i+2], item, child, False)
    return row | dict(reference=name, expected_rectangles=reference.rectangles(ref[j:], css[j:]),
                      property="lane-position-paint", children=[child], to="flex-grow")


def requests(nodes, styles, ref, css, name, path):
    if path == FLEX:
        return [_flex(nodes, styles, ref, css, name)]
    if path == RESIZE:
        if (any(styles[k].get("background-color") != css[k].get("background-color") for k in (1, 2)) or
                {k: v for k, v in styles[0].items() if k != "display"} !=
                {k: v for k, v in css[0].items() if k != "display"}):
            raise ValueError("different resize decorations")
        row, target = _resize(nodes, styles, True), _resize(ref, css, False)
        return [row | dict(reference=name, reference_case=target)]
    rows = []
    for (a, left), (b, right) in zip(_rows(nodes, styles, True), _rows(ref, css, False), strict=True):
        if left != right or not a["children"]:
            raise ValueError("unequal static row sizing ink")
        rows.append(a | dict(reference=name, reference_case=b, panel_index=len(rows)))
    return rows
