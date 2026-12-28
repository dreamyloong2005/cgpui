"""Implicit named lines, negative margins and retained track-name invalidation."""
from copy import deepcopy
from hashlib import sha256

from . import boxes, cascade, diagram, reference, viewport
from .reftest_header import DiagramFixture, caption, stylesheet
from .reftest_sources import source

OFFSET, MUTATION = [f"placement/grid-placement-using-named-grid-lines-00{i}.html" for i in (6, 7)]
_PIN = "2b6be84039b8adc4bf4bc0d09b3f27af10a83892fd9b763049a7a7be0302de00"


def _phases(path, grid):
    if sha256(path.read_bytes()).hexdigest() != _PIN:
        raise ValueError("unreviewed line name mutation")
    doc = DiagramFixture(path, grid)
    if len(doc.scripts) != 1 or doc.stack or doc.special or doc.loose_text or len(doc.nodes) != 5:
        raise ValueError("unexpected line name document")
    # An empty generated ::before is the sole grid item. There are no
    # other child selectors or generated boxes in this reviewed sheet.
    css = stylesheet(doc.css)
    if css.count(".container::before") != 1 or css.count('content: "";') != 1:
        raise ValueError("unsupported generated placement")
    css = css.replace(".container::before", ".container > .generated").replace('content: "";', "")
    nodes = doc.nodes[:2]
    for node in doc.nodes[2:]:
        if node["tag"] != "div" or node["parent"] != -1 or node["text"] or "container" not in node["attrs"]["class"]:
            raise ValueError("unexpected line name target")
        nodes.append(node)
        nodes.append(dict(parent=len(nodes)-1, line=node["line"], tag="div", text="", attrs={"class": "generated"}))
    before = dict(selector="*", css=css, nodes=nodes, check_wrapper=True)
    after = deepcopy(before)
    for n in after["nodes"][2::2]:
        n["attrs"]["class"] += " changed"
    return [before, after]


def requests(grid, name, ref, browser):
    docs = _phases(grid/name, grid) if name == MUTATION else [source(grid/name, grid)]
    other = source(grid/ref, grid)
    *phases, b = cascade.computed_styles([*docs, other], browser)
    if any(viewport.origin(s, diagram=True) is not False for s in (*phases, b)):
        raise ValueError("unexpected line placement viewport")
    target = caption(other["nodes"], b)
    if target[1] != 2 or any(caption(d["nodes"], s) != target for d, s in zip(docs, phases, strict=True)):
        raise ValueError("different line placement captions")
    control = reference.rectangles(other["nodes"], b)
    nodes, a = docs[0]["nodes"], phases[0]
    if name == OFFSET:
        root = dict(a[2])
        # Both dimensions are definite; these two outer margins translate
        # the grid relative to the common caption, not its child.
        dx, dy = (boxes.px(root.pop("margin-"+s)) for s in ("left", "top"))
        if len(nodes) != 4 or max(dx, dy) >= 0 or not {"width", "height"} <= root.keys():
            raise ValueError("unsupported outer margins")
        row = diagram.request(nodes, [*a[:2], root, a[3]], 2)
        row["context"].update(shift_x=dx, shift_y=dy)
        return [row | dict(reference=ref, expected_rectangles=control)]
    if len(control) != 1 or control[0][:2] != [0, 0]:
        raise ValueError("expected a single rectangular block")
    _, _, width, height, *color = control[0]
    final = phases[1]
    rows = []
    for i in range(2, len(nodes), 2):
        tree = [nodes[i], dict(nodes[i+1], parent=0)]
        row = diagram.request(tree, a[i:i+2], 0)
        update = diagram.request(tree, final[i:i+2], 0)
        if (row["context"] != update["context"] or row["children"] != update["children"] or
                row["declarations"] == update["declarations"] or
                row["context"]["width"] != width or row["context"]["height"] != height/3):
            raise ValueError("expected three equal strips with updated grid names")
        rows.append(row | dict(property="definition-lines", to=update["declarations"], reference=ref,
                               panel_index=len(rows), expected_rectangles=[[0, 0, width, height/3, *color]]))
    return rows
