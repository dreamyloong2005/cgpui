"""Translate the reviewed scrollTop/scrollLeft loop, without executing a fixture."""
from hashlib import sha256
import re

from . import diagram, reference, scroll_edges
from .reftest_header import DiagramFixture, stylesheet

OFFSET = {
    "grid-model/grid-scrolled-painting-001.html":
        "05a542336ac461ec078ff11d139446ed4dd057b5ad05de0e986ff636823707bd",
    "grid-model/grid-scrolled-painting-overflow-001.html":
        "06bb00212664712a8097d038e763c15bf56fbe4a9a95f4c70779dd7c1fa6a349",
}
FLOAT = "grid-model/grid-container-scrollbars-sizing-001.html"
FLOAT_REF = "reference/grid-container-scrollbars-sizing-001-ref.html"
REVIEWED = {**OFFSET, **scroll_edges.SCRIPTS,
            FLOAT: "dec80875cd49643fd037698fb1ebbcb0af542c4354bf9b3812e8a70570d9c8fb",
            FLOAT_REF: "c8147258441e0d3c7e6d4e7a12bf3cf10f495d19475b28d1ad0c6118cb1ba755"}


def source(path, grid):
    name = path.relative_to(grid).as_posix()
    if sha256(path.read_bytes()).hexdigest() != REVIEWED.get(name):
        raise ValueError("unreviewed scroll program or root stylesheet")
    f = (scroll_edges.EdgeFixture if name in scroll_edges.SCRIPTS else DiagramFixture)(path, grid)
    if f.stack or f.loose_text or len(f.scripts) != int(name in OFFSET or name in scroll_edges.SCRIPTS):
        raise ValueError("unexpected scrolling fixture")
    rules = "\n".join(f.css)
    if name in (FLOAT, FLOAT_REF):
        # Identical mandatory viewport scrollbar on both sides. Each
        # shrink-to-fit float fits the reduced viewport without clipping.
        rules, count = re.subn(r"html\s*{\s*overflow-x:\s*scroll;\s*}", "", rules)
        if count != 1:
            raise ValueError("missing shared viewport scrollbar")
    return dict(selector="*", nodes=f.nodes, css=stylesheet([rules]), images={}, check_wrapper=True)


def _grid(nodes, styles, i, end):
    if end < i+3 or nodes[i+1]["parent"] != i:
        raise ValueError("missing scroll target")
    port, root = styles[i:i+2]
    attrs = nodes[i]["attrs"]
    if (port.keys() != {"selected", "overflow-x", "overflow-y", "width", "height"} or
            port["overflow-x"] != "hidden" or port["overflow-y"] != "hidden" or
            attrs.get("class") != "scrolledDiv" or root.get("display") != "grid" or
            root.get("width") != "fit-content" or root.get("writing-mode") not in (None, "vertical-lr") or
            root.keys() - {"display", "width", "grid-template-columns", "grid-template-rows",
                           "background-color", "writing-mode", "selected"} or
            any(n["tag"] != "div" or "image" in n or n["text"].strip(reference.SPACE)
                for n in nodes[i:end])):
        raise ValueError("unsupported scrolled Grid")
    tree = [dict(nodes[i+1], parent=-1)]
    for n, s in zip(nodes[i+2:end], styles[i+2:end], strict=True):
        if (n["parent"] != i+1 or s.keys() - reference.BORDER - {"selected", "width", "height",
                "writing-mode", "grid-row-start", "grid-column-start", "background-color"}):
            raise ValueError("unexpected scrolled item")
        tree.append(dict(n, parent=0))
    row = diagram.request(tree, styles[i+1:end], 0)
    row.update(property="grid-scroll-offset")
    # These fixed explicit tracks size the scrollable child, not the
    # viewport, and are independent of the reference's painted block.
    size = []
    for axis in ("columns", "rows"):
        match = re.fullmatch(r"repeat\(([1-9]\d*), (\d+)px\)", root.get("grid-template-"+axis, ""))
        if not match:
            raise ValueError("expected explicit repeated pixel tracks")
        size.append(int(match[1])*int(match[2]))
    if "writing-mode" in root:
        size.reverse()
    for key in ("left", "top"):
        value = attrs.get("data-scroll-"+key, "")
        if not re.fullmatch(r"\d{1,5}", value):
            raise ValueError("nonliteral scroll position")
        row["context"]["scroll_"+key] = int(value)
    row["context"].update(clip_width=reference.length(port["width"]), clip_height=reference.length(port["height"]))
    return row, size


def offsets(test, styles, ref, css, name):
    starts = [i for i, n in enumerate(test) if n["parent"] == -1]
    if not starts or starts[0] != 0 or len(starts) != len(ref):
        raise ValueError("mismatched scroll panes")
    checks = []
    for j, (i, end) in enumerate(zip(starts, [*starts[1:], len(test)], strict=True)):
        n, s = ref[j], css[j]
        if n["parent"] != -1 or n["tag"] != "div" or "image" in n:
            raise ValueError("expected independent painted block")
        if end == i+1:
            if (test[i]["tag"] != "div" or not n["text"].strip() or n["text"] != test[i]["text"] or
                    styles[i] != s or s.keys() - {"selected"}):
                raise ValueError("different scroll labels")
            continue
        if n["text"].strip(reference.SPACE) or s.keys() != {"selected", "width", "height", "background-color"}:
            raise ValueError("unsupported scrolled reference")
        row, size = _grid(test, styles, i, end)
        w, h = (reference.length(s[k]) for k in ("width", "height"))
        x, y = (row["context"]["scroll_"+key] for key in ("left", "top"))
        row.update(reference=name, panel_index=len(checks), expected_rectangles=reference.frame(s, 0, 0, w, h, [0]*4),
                   expected_frame=[w, h, 0, 0, w, h, *size, 0, 0, 0, min(x, size[0]-w), min(y, size[1]-h)])
        checks.append(row)
    if not checks or sum(n["attrs"].get("class") == "scrolledDiv" for n in test) != len(checks):
        raise ValueError("untranslated scroll target")
    return checks
