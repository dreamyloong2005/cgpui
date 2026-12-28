"""Expand only the pinned scrollbars.js constructor and its validated reference override."""
import hashlib
import json
import re
from itertools import product

from .flows_source import cascade


def _compact(code):
    return re.sub(r"\s+", "", re.sub(r"//[^\n]*", "", code))


def _commands(script):
    code = _compact(script)
    pattern = (r'(?:var)?nodes=document\.querySelectorAll\("([.\w>-]+)"\);'
               r'for\(vari=0;i<nodes.length;i\+\+\)\{((?:nodes\[i\]\.scroll(?:Left|Top)=-?\d+;)+)\}')
    ops = []
    while code:
        cmd = re.match(pattern, code)
        if not cmd:
            raise ValueError("unsupported scroll script")
        delta = re.findall(r"scroll(Left|Top)=(-?\d+);", cmd[2])
        ops.append((cmd[1], {k: int(v) for k, v in delta}))
        code = code[cmd.end():]
    return ops


def _node(classes, *children, **extra):
    return dict(attrs={"class": classes}, tag="div", children=list(children), **extra)


def _expand(doc, groups, reverse):
    header, = doc.roots
    doc.roots = []
    for direction, bidi, mode in groups:
        order = (3, 2, 1) if reverse and direction.endswith("reverse") else (1, 2, 3)
        items = [_node(f"leaf{i}", _node("", text=str(i))) for i in order]
        panel = _node("flex " + direction, *items)
        container = _node(f"container {bidi} {mode}", panel)
        doc.roots.append(_node("container-row", container))
    doc.roots.append(header)
    cascade(doc, 16)
    return doc.roots.pop()


def expand(test, control):
    if (test.helper != control.helper or hashlib.sha256(test.helper.encode()).hexdigest() !=
            "7ff290fa232bec69486c639ba510f18fda3f21c13f75c5c4b361c5127ca2d8ee"):
        raise ValueError("changed scroll constructor")
    arguments = [json.loads(re.search(r"var " + name + r" = (\[.+?\]);", test.helper)[1])
                 for name in ("flexDirections", "textDirections", "writingModes")]
    groups = list(product(*arguments))
    loop, = test.scripts
    body, = control.scripts
    if _compact(loop) != ("flexDirections.forEach((flexDirection)=>{varcontainerRow=createContainerRow("
                          "flexDirection);document.body.appendChild(containerRow);});"):
        raise ValueError("unsupported scroll construction")
    override, end = body.split(loop.strip())
    expected = test.helper.split("var createContentNode", 1)[1].split("var createContainerNode", 1)[0]
    expected = expected.replace('var marginShim = document.createElement("div");', "")
    expected = "createContentNode" + expected.replace("createLeafNode(i)", 'createLeafNode(flexDirection.endsWith("reverse")?4-i:i)')
    if _compact(override) != _compact(expected):
        raise ValueError("unsupported reverse-flow construction")
    operations = _commands(end)
    if _expand(test, groups, False) != _expand(control, groups, True):
        raise ValueError("different scroll headings")
    for group, t, c in zip(groups, test.roots, control.roots, strict=True):
        direction, bidi, mode = group
        delta = {}
        for selector, values in operations:
            if selector == "." + direction:
                delta.update(values)
            elif ">" in selector:
                parent, child = selector.split(">")
                if child == "." + direction and set(parent.split(".")[1:]) <= {bidi, mode}:
                    delta.update(values)
        ta, ca = t["children"][0], c["children"][0]
        if ta["style"] != ca["style"] or t["style"] != c["style"]:
            raise ValueError("different scroll wrapper styles")
        yield ta["children"][0], ca["children"][0], delta
