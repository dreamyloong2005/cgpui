"""Translate complete DOM comparison programs, including controls and loops."""
from grid_wpt_support.parsing_literals import unquote


def bottom_pairs(s):
    s.expect("""var elements = document.querySelectorAll(".contentBox, .marginBox");
        for (var i = 0; i < elements.length; i+=2) {
          assert_equals(elements[i].getBoundingClientRect().bottom,
                        elements[i+1].getBoundingClientRect().bottom);
        }""")
    pairs = [i for i, node in enumerate(s.nodes)
             if {"contentBox", "marginBox"} & set(node["attrs"].get("class", "").split())]
    if not pairs or len(pairs) % 2:
        raise ValueError("incomplete paired DOM subjects")
    for a, b in zip(pairs[::2], pairs[1::2], strict=True):
        if s.nodes[a]["parent"] < 0 or s.nodes[a]["parent"] != s.nodes[b]["parent"]:
            raise ValueError("unrelated edges in DOM comparison")
        s.tests.append(("assert_equals", [a, "bottom"], [b, "bottom"]))


def _element(s, metric):
    s.expect("document.getElementById(")
    expr = s.ref(unquote(s.pop()), metric)
    s.expect(").")
    if metric in ("height", "width"):
        s.expect("getBoundingClientRect().")
    s.expect(metric)
    return expr


def ordering(s):
    s.expect("var t=async_test();t.step(function(){assert_equals(")
    for op, metric in (("assert_equals", "offsetTop"), ("lt", "offsetLeft")):
        a = _element(s, metric)
        s.expect("," if op == "assert_equals" else ">=")
        b = _element(s, metric)
        if op == "lt":
            s.expect("),false")
        s.expect(",")
        unquote(s.pop())
        s.expect(");")
        first, second = s.by_id(a[0]), s.by_id(b[0])
        if first["parent"] < 0 or first["parent"] != second["parent"]:
            raise ValueError("offset comparison requires siblings")
        s.tests.append((op, a, b))
        if op == "assert_equals":
            s.expect("assert_equals((")
    s.expect("});t.done();")


def tallest(s):
    s.expect("""function tallestItem(flexbox) {
        return Math.max(...Array.from(flexbox.children, item => item.getBoundingClientRect().height));
      }
      test(() => {var flexbox = document.getElementById(""")
    name = unquote(s.pop())
    ref = s.ref(name, "height")
    s.expect(""");assert_equals(flexbox.getBoundingClientRect().height,tallestItem(flexbox));""")
    s.end_test()
    parent = next(i for i, n in enumerate(s.nodes) if n is s.by_id(name))
    children = [[i, "height"] for i, child in enumerate(s.nodes) if child["parent"] == parent]
    if not children:
        raise ValueError("missing children in tallestItem")
    result = children[0]
    for child in children[1:]:
        result = ["max", result, child]
    s.tests.append(("assert_equals", ref, result))
    s.expect("test(()=>{assert_equals(")
    left = _element(s, "height")
    s.expect(",")
    right = _element(s, "height")
    s.expect(");")
    s.end_test()
    s.tests.append(("assert_equals", left, right))
