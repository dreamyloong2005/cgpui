"""Replay elementFromPoint with real native hit order and DOM retargeting."""
import re

from grid_wpt_support.layout_phases import Stages
from grid_wpt_support.parsing_literals import unquote
from .geometry_boxes import native_box
from .geometry_offsets import body_margins


def hit_program(program, nodes):
    s = Stages([program], nodes)
    s.expect("test(function(t){const")
    if s.take("container"):
        s.expect("=document.querySelector(")
        selector = unquote(s.pop())
        s.expect(");const x=container.offsetLeft +")
        x = int(s.pop())
        s.expect(";const y=container.offsetTop +")
        y = int(s.pop())
        s.expect(";var element=document.elementFromPoint(x,y);assert_equals(element.nodeName,")
        tag = unquote(s.pop())
        s.expect(");assert_equals(element.id,")
        identity = unquote(s.pop())
        s.expect(");")
        if not re.fullmatch(r"#[\w-]+", selector):
            raise ValueError("expected a single hit target")
        target = selector[1:]
        expected = {"tag": tag, "id": identity}
        relative = True
    else:
        s.expect("target=document.getElementById(")
        target = unquote(s.pop())
        s.expect(");assert_equals(target,document.elementFromPoint(")
        x = int(s.pop())
        s.expect(",")
        y = int(s.pop())
        s.expect("));")
        expected = {"id": target}
        relative = False
    s.by_id(target)
    s.expect("},")
    unquote(s.pop())
    s.expect(");")
    if s.pos != len(s.tokens):
        raise ValueError("additional hit assertions")
    return dict(hit=dict(x=x, y=y, relative=relative, target=target, expected=expected))


def pseudo(source):
    nodes, css = source["nodes"], source["css"]
    if "::before" not in css:
        return
    match = re.fullmatch(r'\s*#([\w-]+)::before\s*\{([^{}]+)\}\s*', css)
    root, = nodes
    content = re.search(r'\bcontent:\s*"([A-Za-z]+)"\s*;', css)
    if not match or not content or root["attrs"] != {"id": match[1]} or root["text"]:
        raise ValueError("unsupported hit pseudo-element")
    # Materialize an anonymous formatting box for the generated text. Its
    # event target is the originating DOM element, never the generated box.
    root.update(text=content[1], generated=True)
    source["css"] = "#" + match[1] + " {" + match[2].replace(content[0], "") + "}"


def hit_case(name, source, styles):
    body = body_margins(styles)
    program = source["hit"]
    nodes = source["nodes"]
    root = nodes[0]
    if (root["attrs"].get("id") != program["target"] or source["loose_text"] or
            styles[0].get("display") not in ("flex", "inline-flex")):
        raise ValueError("unsupported document hit origin")
    x, y = program["x"], program["y"]
    if not program["relative"]:
        x, y = x - body["left"], y - body["top"]
    subjects = [dict(id=root["attrs"]["id"], tag=root["tag"].upper())]
    children = []
    if root["text"].strip():
        if len(nodes) != 1:
            raise ValueError("mixed generated and DOM hit targets")
        fields = native_box(root, {**styles[0], "display": "block"}, {}, False)
        text = {k: v for k, v in fields.items() if k.startswith("word_") or
                k in {"space_width", "min_content", "max_content", "line_height"}}
        if "word_0" not in text:
            raise ValueError("expected Ahem hit control")
        children.append(text)
        subjects.append(subjects[0])
    for n, s in zip(nodes[1:], styles[1:], strict=True):
        if n["parent"] != 0:
            if n["attrs"] == {"id": "log"} and not n["text"]:
                continue
            raise ValueError("non-local hit-testing subject")
        child = native_box(n, s, styles[0], False)
        if s.get("position") == "relative":
            child["positioned"] = True
        if s.get("overflow-x") == s.get("overflow-y") == "hidden":
            child["clip_overflow"] = True
        subjects.append(dict(id=n["attrs"].get("id", ""), tag=n["tag"].upper()))
        children.append(child)
    box = native_box(dict(root, text=""), styles[0], {}, True)
    box["children"] = children
    return [dict(kind="hit", name=name, x=x, y=y, subjects=subjects, box=box,
                 expected=program["expected"])]


def compare(case, answer):
    index = int(answer)
    actual = case["subjects"][index] if 0 <= index < len(case["subjects"]) else {}
    ok = all(actual.get(key) == value for key, value in case["expected"].items())
    return dict(status="passed" if ok else "failed", actual=actual, native_node=index)
