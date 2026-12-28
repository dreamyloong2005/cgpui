"""Restricted testharness offset expressions accompanying checkLayout."""
import math
import operator
import re

from .parsing_literals import unquote

_COMPARISONS = {"assert_equals": operator.eq, "assert_not_equals": operator.ne,
                "assert_less_than": operator.lt,
                "assert_greater_than": operator.gt}
_AXES = {"offsetLeft": ("offsetWidth", 0), "offsetTop": ("offsetHeight", 1)}


def _operand(s, bindings):
    name = s.pop()
    if name not in bindings:
        raise ValueError("unknown checkLayout offset variable")
    s.expect(".")
    prop = s.pop()
    if prop not in _AXES:
        raise ValueError("unsupported checkLayout offset attribute")
    extent, axis = _AXES[prop]
    divisor = 0
    if s.take("+"):
        s.expect(name + "." + extent)
        divisor = 1
        if s.take("/"):
            s.expect("2")
            divisor = 2
    parent, index = bindings[name]
    return parent, [index, axis, divisor]


def read(s):
    s.expect("function runTests(){")
    bindings = {}
    while s.take("var"):
        name = s.pop()
        if not re.fullmatch(r"baseline[1-9]\d*", name) or name in bindings:
            raise ValueError("invalid baseline binding")
        s.expect("= document.getElementById(")
        node = s.by_id(unquote(s.pop()))
        s.expect(");")
        root = node["parent"]
        if root < 0 or s.nodes[root]["parent"] >= 0:
            raise ValueError("expected direct children of a top-level grid")
        siblings = [n for n in s.nodes if n["parent"] == root]
        bindings[name] = root, next(i for i, n in enumerate(siblings, 1) if n is node)
    s.expect("checkLayout('.grid',false);")
    seen = set()
    while s.take("test"):
        s.expect("(()=>{")
        op = s.pop()
        if op not in _COMPARISONS:
            raise ValueError("unsupported additional checkLayout assertion")
        s.expect("(")
        root, left = _operand(s, bindings)
        s.expect(",")
        if s.pos < len(s.tokens) and s.tokens[s.pos] in bindings:
            other, right = _operand(s, bindings)
            if other != root:
                raise ValueError("cannot compare unrelated grid coordinates")
        else:
            token = s.pop()
            if not re.fullmatch(r"\d{1,7}", token):
                raise ValueError("expected integer offset threshold")
            right = int(token)
        s.expect(",")
        unquote(s.pop())
        s.expect(")},")
        title = unquote(s.pop())
        if not title or title in seen:
            raise ValueError("missing or duplicate checkLayout assertion title")
        seen.add(title)
        s.expect(");")
        check = dict(mode="offset-relation", title=title, assertion=op, left=left, right=right)
        s.nodes[root].setdefault("offset_assertions", []).append(check)
    if not seen:
        raise ValueError("expected additional offset assertions")
    s.expect("done(); }; document.fonts.ready.then(()=>{ runTests(); })")
    s.check(".grid", True)


def attach(layout, results):
    # Every target must be in the same measured, positioned grid and
    # have a one-to-one DOM-to-native index (no nested native boxes).
    for i, node in enumerate(layout.nodes):
        if "offset_assertions" not in node:
            continue
        root = layout.styles[i]
        matching = [c for c in results if c["line"] == node["line"]]
        if (root.get("display") != "grid" or root.get("position") != "relative" or
                not root.get("selected") or len(matching) != 1 or matching[0]["kind"] != "geometry"):
            raise ValueError("missing or ambiguous offset assertion grid")
        case, = matching
        if (len(layout.children[i]) != len(case["children"]) or
                any("children" in b for b in case["children"]) or
                any("position" in layout.styles[j] for j in layout.children[i])):
            raise ValueError("offset assertion requires simple unpositioned items")
        case["checks"].extend(node["offset_assertions"])


def replay(check, count):
    op = check.get("assertion")
    if op not in _COMPARISONS:
        raise ValueError("unknown offset relation")
    if check.get("mode") == "rect-baseline":
        if (type(check.get("ascent")) is not int or
                any(type(check.get(k)) is not int or not 0 < check[k] < count for k in ("left", "right"))):
            raise ValueError("invalid DOMRect baseline expression")
        return [None, "rect-baseline", op, check["left"], check["right"], check["ascent"]]
    for key in ("left", "right"):
        field = check.get(key)
        if key == "right" and type(field) is int:
            continue
        if (not isinstance(field, list) or len(field) != 3 or
                not all(type(x) is int for x in field) or not 0 < field[0] < count or
                field[1] not in (0, 1) or field[2] not in (0, 1, 2)):
            raise ValueError("invalid native offset expression")
    return [None, "offset-relation", op, check["left"], check["right"]]


def difference(check, bounds):
    def read(operand):
        if type(operand) is int:
            return operand
        index, axis, divisor = operand
        pos = 4 * index + axis
        offset = math.floor(bounds[pos] + .5)
        return offset + (math.floor(bounds[pos + 2] + .5) / divisor if divisor else 0)

    _, mode, op, left, right, *extra = replay(check, len(bounds) // 4)
    if mode == "rect-baseline":
        actual, reference = (bounds[4 * i + 1] + extra[0] for i in (left, right))
    else:
        actual, reference = read(left), read(right)
    if not _COMPARISONS[op](actual, reference):
        return {"actual": actual, "reference": reference}
    return None
