"""Automatic minimum of a Grid item with visible vs scrollable overflow."""
from hashlib import sha256

from . import boxes, cascade, diagram, glyph_paint, reference, viewport
from .parsing_cases import case
from .reftest_header import DiagramFixture, caption, stylesheet

FLEX = "grid-items/grid-item-min-size-auto-overflow-001.html"
AHEM = "grid-items/grid-item-min-size-auto-overflow-002.html"
ABSOLUTE = "grid-items/overflow-hidden-min-content-contribution-in-abs-pos-grid-in-flexbox.html"
MARGINS = {"margin-"+side: "50px" for side in reference.SIDES}
SIZE = {"width": "50px", "height": "50px", "selected": True}
FONT = {"font-size": "50px", "line-height": "50px", "font-family": "Ahem", "selected": True}


def _overflow(mode):
    return {} if not mode else {"overflow-x": mode, "overflow-y": mode}


def _word_clip(word, mode):
    if mode:
        # Overlay profile: no layout reservation. A scrollable computed
        # value disables the automatic minimum, even before any overflow.
        word.update(hidden=True, clip_word=True, scrollable_x=True, scrollable_y=True)


def _flex(tree, styles, i, mode, native):
    outer, word = tree[i:i+2]
    root, leaf = styles[i:i+2]
    box = SIZE | MARGINS | {"display": "inline-grid" if native else "inline-flex"}
    if not mode and not native:
        box["align-items"] = "start"
    font = {"font-size": "100px", "selected": True}
    if (outer["tag"] != "div" or word["tag"] != "div" or outer["parent"] != -1 or word["parent"] != i
            or outer["text"].strip(reference.SPACE) or word["text"] != "X"
            or {k:v for k,v in root.items() if k not in reference.BORDER} != box
            or any(root.get("border-"+side+"-width") != "5px" for side in reference.SIDES)
            or any(leaf.get(k) != v for k,v in (font | _overflow(mode)).items())
            or leaf.keys() - font.keys() - {"color", "background-color"} - _overflow(mode).keys()
            - {"border-"+side+"-color" for side in reference.SIDES}):
        raise ValueError("unsupported single-word inline overflow context")
    style = {k:v for k,v in leaf.items() if not k.startswith("overflow-")}
    child = boxes.dimensions(style) | glyph_paint.label(word["text"], style)
    diagram.decorate(word, style, child, False)
    _word_clip(child, mode)
    layout = {k:v for k,v in root.items() if k not in MARGINS}
    context = boxes.dimensions(layout, True)
    diagram.decorate(outer, layout, context, True)
    if not native:
        context.update(cross_start=not mode)
    return case(outer["line"], "reftest", boxes.template(layout) if native else "",
                property="grid-panel" if native else "overflow-flex", context=context, children=[child])


def _ahem(tree, styles, i, mode, native):
    parent = i+1 if native else i
    word, br = tree[parent:parent+2]
    outer, leaf = styles[i], styles[parent]
    overflow = _overflow(mode)
    if mode == "scroll" and not native:
        overflow["overflow-x"] = "auto"
    if (tree[i]["parent"] != -1 or word["tag"] != "div" or word["text"] != "XX\0XX"
            or word.get("offsets") != [2] or br["tag"] != "br" or br["parent"] != parent
            or br["text"] or styles[parent+1] != FONT | {"display": "inline"}
            or leaf != FONT | overflow | ({} if native else SIZE | MARGINS)):
        raise ValueError("unsupported overflowing Ahem break")
    if not native:
        em = reference.length(leaf["font-size"])
        side = reference.length(leaf["width"]) if mode else 2*em
        return dict(expected_frame=[reference.length(leaf[k]) for k in ("width", "height")],
                    expected_rectangles=[[0, 0, side, side, 0, 0, 0]])
    frame = SIZE | MARGINS | {"display": "grid", "grid-template-columns": "50px", "grid-template-rows": "50px"}
    if (tree[i]["tag"] != "div" or word["parent"] != i or tree[i]["text"].strip(reference.SPACE) or
            outer.keys() != frame.keys() | {"background-color"} or any(outer.get(k) != v for k,v in frame.items())):
        raise ValueError("unknown fixed Ahem area")
    layout = {k:v for k,v in outer.items() if k not in MARGINS}
    context = boxes.dimensions(layout, True)
    diagram.decorate(tree[i], layout, context, True)
    child = boxes.text_run(word["text"], FONT)
    child.update(glyph_r=0, glyph_g=0, glyph_b=0)
    _word_clip(child, mode)
    return case(tree[i]["line"], "reftest", boxes.template(layout), property="grid-panel",
                context=context, children=[child])


def requests(nodes, styles, i, ref, css, j, name):
    flex = name == FLEX
    if (len(nodes)-i != (6 if flex else 12) or len(ref)-j != (6 if flex else 8) or
            any("image" in n for n in nodes[i:]+ref[j:])):
        raise ValueError("missing overflow minimum comparison")
    modes = (None, "auto", "hidden") if flex else ("hidden", "scroll", "auto", None)
    checks = []
    for index, mode in enumerate(modes):
        k, m = i+(2 if flex else 3)*index, j+2*index
        if flex:
            if nodes[k].get("space_before") != ref[m].get("space_before"):
                raise ValueError("different inline spacing")
            row = _flex(nodes, styles, k, mode, True)
            row.update(label_panel=True, reference_case=_flex(ref, css, m, mode, False))
        else:
            row = _ahem(nodes, styles, k, mode, True) | _ahem(ref, css, m, mode, False)
        checks.append(row | dict(panel_index=index, viewport_profile="overlay", item_overflow=mode or "visible"))
    return checks


def absolute(grid, name, ref, browser):
    # A final <div> in the test starts an empty sibling instead of closing
    # the Grid item. The two outer divs implicitly close at EOF in HTML.
    if (sha256((grid/name).read_bytes()).hexdigest() !=
            "db329ae0273f51a3763b90327018e5cbc205b35b8609076e47ec4606d6cc2220"):
        raise ValueError("unreviewed implicit end tags")
    test, other = [DiagramFixture(grid/path, grid) for path in (name, ref)]
    if (test.stack != [1, 2] or other.stack or
            any(f.executable or f.loose_text or f.special or any(f.document_attrs.values()) for f in (test, other))
            or any(n["tag"] != "div" or "image" in n for f in (test, other) for n in f.nodes[1:])):
        raise ValueError("unexpected absolute Grid wrapper")
    inputs = [dict(nodes=f.nodes, css=stylesheet(f.css), selector="*", check_wrapper=True) for f in (test,other)]
    a, b = cascade.computed_styles(inputs, browser)
    if (any(viewport.origin(s, diagram=True) is not False for s in (a,b)) or
            caption(test.nodes,a) != caption(other.nodes,b) or len(a) != 7 or len(b) != 2
            or [n["parent"] for n in test.nodes[1:]] != [-1,1,2,3,4,4] or test.nodes[6]["text"].strip()
            or a[1].keys() != {"selected", "display", "width", "height"} or a[1]["display"] != "flex"
            or a[2] != {"position": "relative", "flex-grow": "1", "selected": True}
            or a[3].get("position") != "absolute" or any(a[3].get(k) != "0px" for k in ("top","bottom"))
            or a[5] != a[6] or a[4] != a[5] | _overflow("hidden") or
            a[5].keys() - {"font-size","font-family","line-height","color","selected"}
            - {"border-"+s+"-color" for s in reference.SIDES}):
        raise ValueError("unknown absolute Grid minimum contribution")
    # A single growing, stretched flex item with no in-flow contents
    # fills its definite containing box. The abspos Grid stretches between
    # top and bottom; the inline axis is shrink-to-fit, not stretched.
    root = {k:v for k,v in a[3].items() if k not in {"top","bottom","position"}}
    root.update(width="fit-content", height=a[1]["height"])
    tree = [dict(test.nodes[3],parent=-1), dict(test.nodes[5],parent=0)]
    row = diagram.request(tree, [root,a[5]], 0, parent=a[1])
    row["context"].update(available_width=reference.length(a[1]["width"]))
    _word_clip(row["children"][0], "hidden")
    return row | dict(reference=ref, property="grid-panel",
                      expected_rectangles=reference.rectangles(other.nodes, b))
