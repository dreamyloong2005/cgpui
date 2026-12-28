"""Audited JS measurement patterns. Resolve IDs within the requested section."""
from grid_wpt_support.parsing_literals import unquote


def _scope(s, section, selector):
    parent = s.nodes.index(s.by_id(section))
    if s.nodes[parent]["tag"] != "section" or selector[0] not in ".#":
        raise ValueError("unsupported section selector")
    for index in range(parent + 1, len(s.nodes)):
        n = s.nodes[index]
        if n["parent"] < parent:
            break
        attrs = n["attrs"]
        if (selector == "#" + attrs.get("id", "") or
                selector[0] == "." and selector[1:] in attrs.get("class", "").split()):
            return index
    raise ValueError("missing section subject")


def _read(s, variables):
    name = s.pop()
    if name.isdigit():
        return int(name)
    s.expect(".")
    if s.take("getBoundingClientRect"):
        s.expect("().")
        metric = s.pop()
        if metric not in ("left", "right"):
            raise ValueError("unexpected rectangle metric")
    else:
        metric = s.pop()
        if metric not in ("offsetWidth", "offsetHeight"):
            raise ValueError("unexpected size metric")
    return [variables[name], metric]


def scoped_promises(s):
    s.expect("promise_setup(() => document.fonts.ready);")
    while s.take("promise_test"):
        s.expect("(async _ => {")
        variables = {}
        while s.take("let") or s.take("const"):
            name = s.pop()
            s.expect("=")
            section = s.pop()
            s.expect(".querySelector(")
            variables[name] = _scope(s, section, unquote(s.pop()))
            s.expect(");")
        size = len(s.tests)
        while s.starts("assert_equals(") or s.starts("assert_less_than_equal("):
            op = s.pop()
            s.expect("(")
            left = _read(s, variables)
            s.expect(",")
            right = _read(s, variables)
            s.expect(")")
            s.take(";")
            s.tests.append((op, left, right))
        if len(s.tests) == size:
            raise ValueError("empty promise_test")
        s.end_test()


def bound_variable(s, ids, variables, name):
    if not s.starts("document.getElementById("):
        target = ids[s.pop()]
        s.expect(".getBoundingClientRect().top-")
        relative = ids[s.pop()]
        s.expect(".getBoundingClientRect().top;")
        variables[name] = ["-", s.ref(target, "top"), s.ref(relative, "top")]
        return
    s.expect("document.getElementById(")
    target = unquote(s.pop())
    s.expect(")")
    if s.take("."):
        if s.take("getBoundingClientRect"):
            s.expect("().top")
            variables[name] = s.ref(target, "top")
        else:
            s.expect("offsetHeight")
            variables[name] = s.ref(target, "offsetHeight")
    else:
        ids[name] = target
    s.expect(";")
