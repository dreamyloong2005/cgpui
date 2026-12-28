"""Clone a leaf after a verified layout flush, preserving DOM preorder."""
from copy import deepcopy
import re

from grid_wpt_support.layout_phases import Stages
from grid_wpt_support.parsing_literals import unquote


def append_clone(script, nodes):
    s = Stages([script], nodes)
    s.expect("document.body.offsetTop; let item=document.querySelector(")
    selector = unquote(s.pop())
    s.expect("); let cloned=item.cloneNode(true); let parent=item.parentElement;")
    s.expect("parent.appendChild(cloned); document.documentElement.classList.remove(")
    if unquote(s.pop()) != "reftest-wait":
        raise ValueError("unexpected readiness state")
    s.expect(");")
    if s.pos != len(s.tokens) or not re.fullmatch(r"\.[a-zA-Z_][\w-]*", selector):
        raise ValueError("unsupported clone script or selector")
    index, = [i for i, n in enumerate(nodes) if selector[1:] in n["attrs"].get("class", "").split()]
    leaf = nodes[index]
    parent = leaf["parent"]
    if (parent < 0 or leaf["tag"] != "div" or "id" in leaf["attrs"] or leaf.get("offsets")
            or any(n["parent"] == index for n in nodes)):
        raise ValueError("expected an anonymous leaf below a parent")
    end = index + 1
    while end < len(nodes) and nodes[end]["parent"] >= parent:
        end += 1
    after = deepcopy(nodes)
    after[parent]["offsets"].append(len(after[parent]["text"]))
    for n in after[end:]:
        if n["parent"] >= end:
            n["parent"] += 1
    after.insert(end, deepcopy(leaf))
    return [nodes, after]
