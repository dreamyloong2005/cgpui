"""Auto tracks, anonymous content and an in-flow block edit in shared lanes."""
from hashlib import sha256
import re

from . import boxes, diagram, reference, subgrid_panels
from .parsing_cases import case
from .reftest_edges import Document
from .reftest_header import caption, stylesheet
from .subgrid_scroll import BASE

HEIGHT = BASE + "dynamic-subgridded-item-height.html"
ARTICLES = BASE + "track-sizing/auto-track-sizing-001.tentative.html"
ANONYMOUS = BASE + "track-sizing/row-auto-track-sizing-001.html"


def source(path, grid):
    if sha256(path.read_bytes()).hexdigest() != "f678f5c40bfcd811a450c00a6a93928904a35d6d6bc837749a78e0df4343ad8b":
        raise ValueError("unreviewed descendant size update")
    doc = Document(path, grid)
    program, = doc.scripts
    edit = re.fullmatch(r"\s*document\.body\.offsetHeight;\s*document\.getElementById\('inner'\)"
                        r"\.style\.height = '(\d+px)';\s*", program)
    if (not edit or doc.stack or doc.special or doc.loose_text or doc.scripts_seen != 1 or
            doc.nodes[-1]["attrs"] != {"id": "inner"}):
        raise ValueError("expected a height edit after a layout flush")
    return dict(selector="*", css=stylesheet(doc.css), nodes=doc.nodes, images=[], check_wrapper=True,
                descendant_height=boxes.px(edit[1]))


def articles(nodes, styles, ref, css, name):
    rows = []
    for a, b in zip(subgrid_panels._panels(nodes, styles), subgrid_panels._panels(ref, css), strict=True):
        tree, rules = a
        root = rules[0].copy()
        axis = root.pop("grid-lanes-direction", None)
        if (tree[0].get("space_before") != b[0][0].get("space_before") or
                root.get("display") != "inline-grid-lanes" or axis not in ("row", "column") or
                b[1][0].get("display") != "inline-grid"):
            raise ValueError("different inline article flow")
        # Use the same anonymous item builder on both sides, but keep
        # the lane root, including its explicitly chosen stacking axis.
        row = subgrid_panels._article(tree, [dict(root, display="inline-grid"), *rules[1:]], True)
        row["context"].update(grid_profile=1, lane_tree=True)
        row.update(declarations=boxes.template(root)+";grid-lanes-direction:"+axis,
                   reference=name, panel_index=len(rows), reference_case=subgrid_panels._article(*b, True))
        rows.append(row)
    if not rows:
        raise ValueError("missing inline articles")
    return rows


def square(nodes, styles, ref, css, name, height):
    header, start = caption(nodes, styles)
    match, first = caption(ref, css)
    wrapper, root, shared, *blocks = styles[start:]
    if (not header or header != match or first != len(ref)-1 or
            wrapper.keys() != {"width", "height", "background-color", "selected"} or
            root.get("display") != "grid-lanes" or shared.get("display") != "grid" or
            any(n["tag"] != "div" or n["parent"] != (i-1 if i > start else -1) or
                (i != start+2 or height is not None) and n["text"].strip() or "image" in n
                for i, n in enumerate(nodes[start:], start))):
        raise ValueError("unexpected lane sizing diagram")
    width, h = (boxes.px(wrapper[k]) for k in ("width", "height"))
    backdrop = reference.frame(wrapper, 0, 0, width, h, [0]*4)
    expected = reference.rectangles(ref[first:], css[first:])
    if not backdrop or not expected:
        raise ValueError("missing lane sizing reference or backdrop")
    ctx = dict(grid_profile=1, lane_tree=True)
    if height is not None:
        if (len(blocks) != 2 or set(blocks[0]) != {"background-color", "selected"} or
                blocks[1] != {"selected": True} or root.keys() != {"display", "grid-template-columns", "selected"} or
                shared != {"display": "grid", "grid-template-columns": "subgrid", "overflow-x": "clip",
                           "overflow-y": "clip", "selected": True} or height <= 0):
            raise ValueError("unexpected shared block height update")
        ctx.update(width=width, edited_height=height)
        block = {}
        diagram.put_color(block, "fill", reference.color(blocks[0]["background-color"]))
        row = case(nodes[start+1]["line"], "reftest", boxes.template(root), "lane-block-edit",
                   context=ctx, children=[dict(template=boxes.template(shared), hidden=True, children=[block],
                                                scrollable_x=False, scrollable_y=False)])
    else:
        leaf = nodes[start+2]
        clear = "rgba(0, 0, 0, 0)"
        run = {"font-family": "Ahem", "font-size": "25px", "line-height": "25px", "color": clear,
               "selected": True, **{f"border-{e}-color": clear for e in ("top", "right", "bottom", "left")}}
        if (blocks or root != run | {"display": "grid-lanes", "width": "min-content",
                                     "background-color": root.get("background-color")} or
                shared != run | {"display": "grid", "grid-template-columns": "auto", "grid-template-rows": "subgrid",
                                 "grid-row-start": "1", "grid-row-end": "-1"} or
                not re.fullmatch(r"X+(?:\s+X+)*", leaf["text"].strip())):
            raise ValueError("expected transparent Ahem run in row subgrid")
        content = boxes.text_run(leaf["text"].strip(), shared)
        item = boxes.dimensions(shared) | dict(template=boxes.template(shared), children=[content])
        ctx.update(available_width=width)
        diagram.put_color(ctx, "fill", reference.color(root["background-color"]))
        row = case(nodes[start+1]["line"], "reftest", boxes.template(root), context=ctx, children=[item])
    return row | dict(reference=name, expected_rectangles=expected, backdrop=backdrop)
