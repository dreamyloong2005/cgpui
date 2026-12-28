"""Literal nested Flex tree and canvas permutations in the pinned CSS tests."""
from itertools import product

from grid_wpt_support.parsing_literals import unquote


def _node(nodes, line, parent=-1, **attrs):
    nodes.append(dict(tag="div", parent=parent, line=line, attrs=attrs, text=""))
    return len(nodes) - 1


def _property(program, var):
    program.expect(var + "=")
    value = unquote(program.pop())
    program.expect(";")
    return value


def _array(program, key):
    program.expect("for(let " + key + " of")
    values = program.value(0)
    program.expect("){")
    return values


def _selector(s):
    s.read_check()
    s.take(";")
    if s.pos != len(s.tokens) or not s.done:
        raise ValueError("extra generated assertions")
    return s.observations[0][0], s.nodes, None


def nested(s):
    names = ["outerFlexDirection", "innerFlexDirection", "placeContent", "minHeight", "flex"]
    axes = [_array(s, key) for key in names]
    line = s.lines[s.pos]
    s.expect('const outer = document.createElement("div");')
    cls = _property(s, "outer.className")
    display = _property(s, "outer.style.display")
    s.expect("outer.style.flexDirection=outerFlexDirection;")
    outer_border = _property(s, "outer.style.border")
    outer_height = _property(s, "outer.dataset.expectedClientHeight")
    s.expect('const inner = document.createElement("div");')
    basis = _property(s, "inner.style.flexBasis")
    inner_display = _property(s, "inner.style.display")
    s.expect("""inner.style.flexDirection = innerFlexDirection;
                inner.style.placeContent = placeContent; inner.style.minHeight = minHeight;""")
    inner_border = _property(s, "inner.style.border")
    inner_height = _property(s, "inner.dataset.expectedClientHeight")
    s.expect('const content1 = document.createElement("div");content1.style.flex=flex;')
    content_border = _property(s, "content1.style.border")
    content_height = _property(s, "content1.dataset.expectedHeight")
    s.expect("const content2=content1.cloneNode();")
    labels = [_property(s, f"content{i}.textContent") for i in (1, 2)]
    s.expect("""inner.appendChild(content1);inner.appendChild(content2);
        outer.appendChild(inner);document.body.appendChild(outer);}}}}
        document.body.appendChild(document.createElement("br"));}""")
    for outer in axes[0]:
        for inner, place, minimum, flex in product(*axes[1:]):
            root = _node(s.nodes, line, **{"class": cls, "data-expected-client-height": outer_height,
                         "style": f"display:{display};flex-direction:{outer};border:{outer_border}"})
            item = _node(s.nodes, line, root, **{"data-expected-client-height": inner_height,
                         "style": f"display:{inner_display};flex-direction:{inner};flex-basis:{basis};"
                                  f"place-content:{place};min-height:{minimum};border:{inner_border}"})
            for label in labels:
                i = _node(s.nodes, line, item, **{"data-expected-height": content_height,
                          "style": f"flex:{flex};border:{content_border}"})
                s.nodes[i]["text"] = label
        s.nodes[_node(s.nodes, line)]["tag"] = "br"
    return _selector(s)


def canvas(s):
    s.expect('let canvas = document.createElement("canvas");canvas.width=')
    size = _property(s, "canvas.height")
    s.expect('let item = document.createElement("div");item.appendChild(canvas);item.dataset.expectedWidth=')
    expected = _property(s, "item.dataset.expectedHeight")
    s.expect('let container = document.createElement("div");container.appendChild(item);'
             'let tests=document.getElementById(')
    tests = s.by_id(unquote(s.pop()))
    s.expect(");")
    parent = next(i for i, item in enumerate(s.nodes) if item is tests)
    if parent + 1 < len(s.nodes) and s.nodes[parent + 1]["parent"] >= parent:
        raise ValueError("nonempty canvas parent")
    line = s.lines[s.pos]
    directions = _array(s, "direction")
    s.expect('container.className="container "+direction;for(let stretchSize of [false,true]){'
             'item.className="item"+(stretchSize?" stretch-size":"");')
    basis = _array(s, "flexBasis")
    s.expect("item.style.flexBasis=flexBasis;tests.appendChild(container.cloneNode(true));}}}")
    tail = s.nodes[parent + 1:]
    if any(n["parent"] != -1 for n in tail):
        raise ValueError("nested canvas siblings")
    del s.nodes[parent + 1:]
    for direction, suffix, flex_basis in product(directions, ["", " stretch-size"], basis):
        root = _node(s.nodes, line, parent, **{"class": "container " + direction})
        item = _node(s.nodes, line, root, **{"class": "item" + suffix, "style": f"flex-basis:{flex_basis}",
                     "data-expected-width": expected, "data-expected-height": expected})
        i = _node(s.nodes, line, item, width=size, height=size)
        s.nodes[i].update(tag="canvas", image=dict(image_width=int(size), image_height=int(size)))
    s.nodes.extend(tail)
    return _selector(s)
