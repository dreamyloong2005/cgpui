"""Translate tail removals and forced layout steps without JS execution."""
from copy import deepcopy
import re

from grid_wpt_support.layout_phases import Stages, style
from grid_wpt_support.parsing_literals import unquote


def _remove(s):
    s.expect("document.body.offsetTop; var targets = document.getElementsByClassName(")
    cls = unquote(s.pop())
    s.expect(");for(var i=targets.length - 1;i>=0;i--){targets[i].remove();};")
    targets = {i for i, n in enumerate(s.nodes) if cls in n["attrs"].get("class", "").split()}
    if not targets:
        raise ValueError("missing removal target")
    changed, mapping = [], {-1: -1}
    for i, node in enumerate(s.nodes):
        parent = node["parent"]
        if i in targets:
            if (parent < 0 or node.get("offsets") or any(
                    item["parent"] == parent for item in s.nodes[i + 1:])):
                raise ValueError("only the last leaf can be removed")
            continue
        mapping[i] = len(changed)
        changed.append(dict(node, parent=mapping[parent]))
    return [s.nodes, changed]


def _resize(s):
    s.expect("for(const flex of document.querySelectorAll(")
    cls = unquote(s.pop())
    if not cls.startswith("."):
        raise ValueError("class expected")
    s.expect(")){")
    stages = [deepcopy(s.nodes)]
    for _ in range(2):
        s.expect("flex.offsetWidth; flex.")
        child = s.take("firstElementChild")
        if child:
            s.expect(".")
        s.expect("style.")
        axis = s.pop()
        if axis not in ("width", "height"):
            raise ValueError("not a size mutation")
        s.expect("=")
        value = unquote(s.pop())
        s.expect(";")
        targets = s.by_class(cls[1:])
        for index, node in enumerate(s.nodes):
            if not any(item is node for item in targets):
                continue
            if child:
                node = s.nodes[index + 1]
                if node["parent"] != index:
                    raise ValueError("missing first element")
            style(node, axis, value)
        stages.append(deepcopy(s.nodes))
    s.expect("}")
    return stages


def special(program, nodes):
    s = Stages([program], nodes)
    if s.starts("function update(){document.body.offsetHeight;document.body.style.height"):
        s.expect("function update(){ document.body.offsetHeight;")
        heights = [None]
        for _ in range(2):
            s.expect("document.body.style.height=")
            value = unquote(s.pop())
            if not re.fullmatch(r"\d+px", value):
                raise ValueError("non-pixel body mutation")
            heights.append(value)
            s.expect(";document.body.offsetHeight;")
        s.read_check()
        s.expect(";} update()")
        s.take(";")
        if s.pos != len(s.tokens) or not s.done:
            raise ValueError("unrecognized body resize")
        return [dict(nodes=deepcopy(nodes), selector=s.observations[0][0], body_height=h) for h in heights]
    if s.starts("document.body.offsetLeft;document.body.classList.add("):
        s.expect("document.body.offsetLeft;document.body.classList.add(")
        cls = unquote(s.pop())
        s.expect(");")
        s.read_check()
        s.take(";")
        if not re.fullmatch(r"[a-z]+", cls) or s.pos != len(s.tokens) or not s.done:
            raise ValueError("unrecognized body class change")
        return [dict(nodes=deepcopy(nodes), selector=s.observations[0][0], add_class=c) for c in (None, cls)]
    remove = s.starts("document.body.offsetTop;var targets=document.getElementsByClassName(")
    if remove:
        phases = _remove(s)
    elif s.starts("for(const flex of document.querySelectorAll("):
        phases = _resize(s)
    else:
        return None
    s.read_check()
    s.take(";")
    if s.pos != len(s.tokens) or not s.done:
        raise ValueError("unrecognized additional relayout step")
    return [dict(selector=s.observations[0][0], nodes=row, remove_tail=remove) for row in phases]


def body_flex(css, nodes, classes):
    if classes != "flexbox column" or "body" not in css:
        raise ValueError("unsupported body class")
    # A body that is itself a flex container must be laid out natively.
    # Mirror its authored rules on a synthetic root, not the hidden iframe.
    css = re.sub(r"\bbody\s*\{", ".native-body {", css)
    body = dict(tag="div", parent=-1, text="", line=1, attrs={"class": "native-body " + classes})
    return css, [body, *(dict(n, parent=n["parent"] + 1) for n in nodes)]
