"""Inert expansion of the two writing-mode loops and the control's scroll edits."""
from hashlib import sha256
import re

from .flow_overflow_boxes import native, panels, ranges
from .flows_source import cascade
from .position_style import px

# Guard the markup constructors, not their arrays, CSS, or scroll arguments.
_LOOPS = ("3cc8bfc2c554a84b133a1297f6e1ff31d2576fd55df6a6633753b7e591da95b6",
          "5c7c347e3ded335497a0da703511b27dc153037ce9e4fa4334b060636ab4eae1")


def _loop(doc, names, ref):
    script, = doc.scripts
    args = []
    for name in names:
        match = re.match(r"\s*var " + name + r"\s*=\s*\[\s*('[a-z -]+'(?:,\s*'[a-z -]+')*)\s*\];", script)
        if not match:
            raise ValueError("expected a literal string array")
        args.append(re.findall(r"'([a-z -]+)'", match[1]))
        script = script[match.end():]
    constructor, *edits = script.split("Array.prototype.")
    if sha256(constructor.strip().encode()).hexdigest() != _LOOPS[ref] or bool(edits) != ref:
        raise ValueError("different scrolling markup program")
    offsets = {}
    for edit in edits:
        m = re.fullmatch(r'forEach\.call\(document\.querySelectorAll\("\.(\w+)"\), function\(element\) \{'
                         r'\s*element\.firstChild\.scroll(Left|Top) = (-?\d+);\s*\}\);\s*', edit)
        if not m or m[1] in offsets:
            raise ValueError("unsupported scroll write")
        offsets[m[1]] = (m[2], int(m[3]))
    return args, offsets


def _node(name, *children):
    return dict(tag="div", attrs={"class": name}, children=list(children))


def _cell(outer, inner):
    return _node("container " + outer, _node("flexbox " + inner, _node("")))


def _positions(test, control):
    (modes, flows), _ = _loop(test, ("writingModes", "flexDirections"), False)
    (directions,), offsets = _loop(control, ("results",), True)
    test.roots = [_node("test-row", *[_cell(m, f) for f in flows]) for m in modes]
    controls = [_cell(d, "vertical-rl" if 3 < i < 8 else "") for i, d in enumerate(directions)]
    control.roots = [_node("test-row", *controls[i:i+4]) for i in range(0, len(controls), 4)]
    cascade(test, 16)
    cascade(control, 16)
    for row, target in zip(test.roots, control.roots, strict=True):
        if row["style"] != target["style"]:
            raise ValueError("different rows")
        for outer, other in zip(row["children"], target["children"], strict=True):
            if {k: v for k, v in outer["style"].items() if k != "writing-mode"} != other["style"]:
                raise ValueError("different panel wrappers")
            delta = dict(offsets[key] for key in other["attrs"]["class"].split() if key in offsets)
            yield outer["children"][0], other["children"][0], delta


def _checks(test, control):
    for panel, ref, delta in _positions(test, control):
        leaf, = panel["children"]
        solid, = ref["children"]
        a, b = leaf["style"], solid["style"]
        css = ref["style"]
        if (css["display"] != "block" or panel["style"]["display"] != "flex" or
                css["overflow"] != "auto" or panel["style"]["overflow"] != "auto" or
                a["background"] != b["background"] or not b["background"].startswith("radial-gradient(") or
                b.keys() - {"width", "height", "background", "writing-mode"} or
                css.keys() - {"width", "height", "overflow", "display", "writing-mode"}):
            raise ValueError("different gradient or scroll model")
        size = [px(css[k]) for k in ("width", "height")]
        content = [px(b[k]) for k in ("width", "height")]
        dx, dy = (n - c for n, c in zip(content, size))
        rtl = css.get("writing-mode") == "vertical-rl"
        x = min(dx, max(0, (dx if rtl else 0) + delta.get("Left", 0)))
        y = min(dy, max(0, delta.get("Top", 0)))
        if x not in (0, dx) or y not in (0, dy) or min(dx, dy) <= 0:
            raise ValueError("not an edge scroll")
        box = native(panel)
        yield box, [[0, 0, *size], [-x, -y, *content]], ranges(box, size, 0, content, (bool(x), bool(y)))


def collect(test, control):
    from .overflow_ink_control import attach
    checks = panels(_checks(test, control))
    def scrollers(doc):
        return (outer["children"][0] for row in doc.roots for outer in row["children"])
    attach(checks[0], zip(scrollers(test), scrollers(control), strict=True))
    return checks
