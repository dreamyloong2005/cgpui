"""Translate standalone resolved-track and intrinsic subgrid width probes."""
from hashlib import sha256

from .boxes import px, root_box
from .definition_sources import Statements
from .harness_boxes import grid_style
from .harness_sources import Source
from .parsing_cases import case
from .parsing_literals import unquote

# The pinned loop compares each .grid's resolved grid-template-columns
# against expectedResults[i] in document order and appends text on failure.
LOOP = "fff8b7087f46ba2b41ffda6953c4d23b2dd1ef3ad11348939361fd2f951318fb"


def extract(path):
    doc = Source(path)
    assignment, sep, loop = doc.code.partition("];")
    if not sep or sha256(loop.encode()).hexdigest() != LOOP:
        raise ValueError("unrecognized subgrid comparison")
    script = Statements(assignment + "]", doc.line)
    script.expect("const expectedResults=[")
    results = []
    while not script.take("]"):
        results.append((script.lines[script.pos], unquote(script.pop())))
        if not script.take(","):
            script.expect("]")
            break
    if script.pos != len(script.tokens):
        raise ValueError("extra statements before subgrid comparison")
    grids = [i for i, n in enumerate(doc.nodes) if "grid" in n["attrs"].get("class", "").split()]
    for index, (line, expected) in zip(grids, results, strict=True):
        parent = doc.nodes[index]["parent"]
        if parent < 0 or doc.nodes[parent]["parent"] != -1:
            raise ValueError("unexpected grid parent")
        wrapper = doc.style(parent, {"display", "width", "border"})
        style = doc.style(index, {"display", "grid-auto-rows", "grid-template-columns", "background"})
        if (style.get("display") != "grid" or wrapper.get("display") != "inline-block" or
                "width" not in wrapper or doc.children[parent] != [index]):
            raise ValueError("expected a grid inside a definite inline block")
        items = []
        for n in doc.children[index]:
            if doc.nodes[n]["tag"] != "div" or doc.children[n]:
                raise ValueError("expected empty grid items")
            child = doc.style(n, {"grid-column"})
            items.append(dict(declarations=grid_style(child, True)))
        yield case(line, "resolved", grid_style(style), "grid-template-columns", expected,
                   context=root_box(style, wrapper), children=items)


def _inequalities(doc, width):
    script = Statements(doc.code, doc.line)
    script.expect("test(()=>{")
    for name in ("wrapper", "outer", "subgrid", "child"):
        script.expect(f'const {name}=document.getElementById("{name}");')
    checks = []
    for left, right, index, key, limit in (
            ("outer.offsetWidth", "wrapper.offsetWidth", 0, "width", {"value": width}),
            ("subgrid.offsetWidth", "outer.offsetWidth", 1, "width", {"relative_to": 0}),
            ("child.offsetLeft+child.offsetWidth", "subgrid.offsetLeft+subgrid.offsetWidth",
             2, "right", {"relative_to": 1})):
        line = script.lines[script.pos]
        script.expect(f"assert_less_than_equal({left},{right},")
        unquote(script.pop())
        script.expect(");")
        checks.append(dict(line=line, index=index, key=key, mode="offset-le", **limit))
    script.expect("},")
    unquote(script.pop())
    script.expect(");")
    if script.pos != len(script.tokens):
        raise ValueError("unexpected statements after subgrid measurements")
    return checks


def intrinsic_width(path):
    doc = Source(path)
    ids = [doc.ids[k] for k in ("wrapper", "outer", "subgrid", "child")]
    wrapper, outer, subgrid, child = ids
    if (any(doc.nodes[i]["tag"] != "div" for i in ids) or doc.children[child] or
            doc.nodes[wrapper]["parent"] != -1 or
            any(doc.children[p] != [q] for p, q in zip(ids, ids[1:]))):
        raise ValueError("unexpected subgrid structure")
    parent = doc.style(wrapper, {"width"})
    style = doc.style(outer, {"display", "grid-template-columns"})
    sub = doc.style(subgrid, {"display", "grid-column", "grid-template-columns", "gap",
                              "max-width", "margin", "padding", "box-sizing"})
    item = doc.style(child, {"grid-column", "height", "background"})
    width = px(parent["width"])
    if (style["display"] != "grid" or sub["display"] != "grid" or
            sub["grid-template-columns"] != "subgrid" or sub["box-sizing"] != "border-box" or
            sub["margin"] != "0" or sub["padding"] != "0" or not width.is_integer() or width <= 0):
        raise ValueError("expected a definite-width wrapper with a zero-inset subgrid")
    # Retain rem and ch for native conversion using the host CSS context.
    leaf = dict(declarations=grid_style(item, True), height=px(item["height"]))
    nested = dict(template=grid_style(sub), children=[leaf],
                  declarations=grid_style(sub, True) + ";max-width:" + sub["max-width"])
    checks = _inequalities(doc, width)
    yield case(checks[0]["line"], "geometry", grid_style(style),
               context=root_box(style, parent), children=[nested], checks=checks)
