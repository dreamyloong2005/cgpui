"""Fully consumed DOM programs that require several native layout snapshots."""
from copy import deepcopy

from grid_wpt_support.layout_phases import Stages, style
from grid_wpt_support.parsing_literals import unquote
from .geometry_text import text_fields


def _existing(s, key):
    s.expect("var " + key + "=document.getElementById(")
    node = s.by_id(unquote(s.pop()))
    s.expect(");")
    return node


def _property(s, target, variable, name):
    s.expect(f"{variable}.style.{name}=")
    value = unquote(s.pop())
    s.expect(";")
    style(target, name, value)


def positioned(script, nodes):
    s = Stages([script], nodes)
    flex = _existing(s, "flex")
    s.expect("flex.offsetWidth;")
    sibling = _existing(s, "it2")
    _property(s, sibling, "it2", "width")
    s.expect("flex.offsetWidth;")
    intermediate = deepcopy(s.nodes)
    _property(s, flex, "flex", "top")
    child = _existing(s, "child")
    _property(s, child, "child", "top")
    s.expect("flex.offsetWidth;")
    if s.pos != len(s.tokens):
        raise ValueError("more changes after positioned child update")
    return [nodes, intermediate, s.nodes]


def removal(script, nodes):
    s = Stages([script], nodes)
    s.expect("function go(){")
    flex = s.by_id("flex")
    if flex.get("has_comment") or not flex.get("offsets"):
        raise ValueError("expected an element followed by one anonymous item")
    offset = flex["offsets"][-1]
    if flex["text"][:offset].strip():
        raise ValueError("unexpected leading flex text")
    if s.starts("flex.getBoundingClientRect()"):
        s.expect("flex.getBoundingClientRect(); flex.removeChild(flex.lastChild);")
        run = flex["text"][offset:]
        final = flex["text"][:offset]
    else:
        if flex["text"][offset:]:
            raise ValueError("unsupported adjacent text")
        s.expect("let whitespace=document.createTextNode(")
        space = unquote(s.pop())
        s.expect(");let text=document.createTextNode(")
        run = unquote(s.pop())
        s.expect(");flex.appendChild(whitespace);flex.appendChild(text);flex.offsetHeight;text.remove();")
        if not space or space.strip(" "):
            raise ValueError("non-collapsible run")
        final = flex["text"] + space
        run = space + run
    s.expect("}")
    if s.pos != len(s.tokens) or not run.strip():
        raise ValueError("incomplete text removal")
    flex["text"] = final
    before = deepcopy(s.nodes)
    before[s.nodes.index(flex)]["removed_run"] = run
    return [before, s.nodes]


def removed_runs(first, nodes, styles, inputs):
    for i, n in enumerate(nodes[first:]):
        if run := n.get("removed_run"):
            row, s = inputs[i], styles[first+i]
            if not row.get("flex") or n["parent"] != -1 or not row.get("children"):
                raise ValueError("anonymous removal needs a flex root")
            fields = text_fields(dict(n, text=run, offsets=[]), {"font-size": s.get("font-size", "16px"),
                                 "font-family": s.get("font-family", nodes[0].get("default_family", ""))})
            fields["text_anonymous"] = True
            row["children"].append(fields)
