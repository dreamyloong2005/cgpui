"""Replay the reviewed implicit-track generator against independent relative blocks."""
from hashlib import sha256

from . import cascade, diagram, reference, viewport
from .reftest_header import DiagramFixture, stylesheet
from .reftest_sources import source

NAME = "implicit-grids/grid-support-grid-auto-columns-rows-003.html"
REF = "reference/grid-support-grid-auto-columns-rows-003-ref.html"
_PROGRAM = "20f2350549e04a83fa9266c126217281b038655458e2531f2725c82328244e13"
_IDS = ["zero", "one", "two", "three"]


def _generate(path, grid):
    if sha256(path.read_bytes()).hexdigest() != _PROGRAM:
        raise ValueError("unreviewed implicit-track generation script")
    doc = DiagramFixture(path, grid)
    if [n["attrs"].get("id") for n in doc.nodes] != ["wrapper", *_IDS] or len(doc.scripts) != 1:
        raise ValueError("unexpected generator targets")
    nodes = doc.nodes

    def append(parent, cls):
        nodes.append(dict(tag="div", attrs={"class": cls}, parent=parent, text="", line=nodes[parent]["line"]))
        return len(nodes)-1

    # The script appends left items from the inside out. Source order is
    # significant for the explicit/right overlap in the zero-track group.
    for parent in range(1, 5):
        for left in range(4):
            for right in range(4):
                if not left + right:
                    continue
                panel = append(parent, "grid")
                for index in range(1, left+1):
                    append(panel, "item-left"+str(index))
                append(panel, "item-explicit")
                for index in range(1, right+1):
                    append(panel, "item-right"+str(index))
    return dict(selector="*", nodes=nodes, css=stylesheet(doc.css), check_wrapper=True)


def _groups(nodes, css, test):
    if viewport.origin(css, diagram=True) is not False:
        raise ValueError("unexpected implicit track viewport")
    plain = {"selected": True} if test else {"selected": True, "position": "relative"}
    wrap = css[0]
    if (wrap != plain | {"display": "grid", "grid-template-columns": "50px 50px 50px 50px"} or
            nodes[0]["parent"] != -1):
        raise ValueError("expected four definite columns")
    children = [[] for n in nodes]
    for i, n in enumerate(nodes):
        if n["tag"] != "div" or n["text"].strip(reference.SPACE) or "image" in n:
            raise ValueError("unexpected generated panel content")
        if i:
            if not 0 <= n["parent"] < i:
                raise ValueError("invalid implicit panel ancestry")
            children[n["parent"]].append(i)
    if [nodes[i]["attrs"].get("id") for i in children[0]] != _IDS:
        raise ValueError("unexpected implicit track columns")
    for column, parent in enumerate(children[0]):
        if css[parent] != plain or len(children[parent]) != 15:
            raise ValueError("incomplete implicit panel column")
        width = reference.length(wrap["grid-template-columns"].split()[column])
        for index in children[parent]:
            cells = children[index]
            if not cells or any(children[i] for i in cells) or not test and css[index] != plain:
                raise ValueError("unknown implicit panel shape")
            tree = [dict(nodes[index], parent=-1), *(dict(nodes[i], parent=0) for i in cells)]
            yield width, tree, [css[index], *(css[i] for i in cells)]


def requests(grid, ref, browser):
    if ref != REF:
        raise ValueError("unexpected implicit track reference")
    test, other = _generate(grid/NAME, grid), source(grid/ref, grid)
    a, b = cascade.computed_styles([test, other], browser)
    pairs = zip(_groups(test["nodes"], a, True), _groups(other["nodes"], b, False), strict=True)
    rows = []
    for (width, tree, styles), (control, _, match) in pairs:
        if width != control or styles[0].get("display") != "grid":
            raise ValueError("unpaired implicit column")
        row = diagram.request(tree, styles, 0, parent={"width": str(width)+"px"})
        layers, height = [], 0
        for s in match[1:]:
            if (s.keys() - {"width", "height", "background-color", "left", "position", "selected"} or
                    s.get("position") != "relative"):
                raise ValueError("expected relative block cells")
            x, w, h = (reference.length(s.get(k, "0px")) for k in ("left", "width", "height"))
            if x < 0 or x+w > width or min(w, h) <= 0:
                raise ValueError("out-of-bounds implicit track control")
            layers.extend(reference.frame(s, x, height, w, h, [0]*4))
            height += h
        rows.append(row | dict(property="grid-panel", panel_index=len(rows), reference=ref,
                               expected_frame=[width, height], expected_rectangles=layers))
    return rows
