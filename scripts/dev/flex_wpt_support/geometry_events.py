"""Inert DOM event transitions: each path consumes the entire script."""
from copy import deepcopy

from grid_wpt_support.layout_phases import Stages, style
from grid_wpt_support.parsing_literals import unquote
from .geometry_observations import sections, position


def _finish(s):
    if s.pos != len(s.tokens):
        raise ValueError("additional event or assertion")


def _mutate(s):
    s.expect("function mutateContent(){document.querySelectorAll(")
    names = unquote(s.pop()).split(", ")
    s.expect(").forEach((element)=>{element.innerHTML+=")
    text = unquote(s.pop())
    if "<" in text or "&" in text:
        raise ValueError("not a plain text mutation")
    s.expect(";});")
    for name in names:
        target = s.by_id(name.removeprefix("#"))
        if target.get("offsets"):
            raise ValueError("non-text mutation")
        target["text"] += text
    while s.starts("document.querySelector("):
        s.expect("document.querySelector(")
        target = s.by_id(unquote(s.pop()).removeprefix("#"))
        s.expect(").style.")
        key = s.pop()
        if key not in ("width", "height"):
            raise ValueError("unexpected size mutation")
        s.expect("=")
        style(target, key, unquote(s.pop()))
        s.expect(";")
    s.expect("document.querySelectorAll(")
    targets = unquote(s.pop()).split(", ")
    s.expect(").forEach((element)=>{element.style.alignItems=")
    value = unquote(s.pop())
    for name in targets:
        style(s.by_id(name.removeprefix("#")), "align-items", value)
    s.expect(""";});}document.body.offsetHeight;mutateContent();document.body.offsetHeight;
        let tests = document.querySelectorAll(".test");
        tests.forEach((element) => {
          test(function() {
            let expectedHeight = element.getAttribute("data-expected-height");
            assert_equals(element.offsetHeight, Number(expectedHeight), "height");
          });
        });""")
    _finish(s)
    return dict(only_selected_height=True, outer_grid=True)


def event_phases(program, fixture):
    if not any(key in program for key in ("function mutateContent", "function changeImage",
                                          "document.body.offsetTop", "innerText", "borderWidth",
                                          "beforePosition", "checkLayout('#")):
        return None
    s = Stages([program], fixture.nodes)
    before = deepcopy(s.nodes)
    extra = {}
    if s.starts("checkLayout(") and " ." in program and program.count("checkLayout(") > 1:
        return sections(s)
    if s.starts("var absolute=") and "beforePosition" in program:
        return position(s, before)
    if s.starts("function mutateContent"):
        extra = _mutate(s)
        return [dict(nodes=ns, selector=".test", **extra) for ns in (before, s.nodes)]
    if s.starts("function changeImage"):
        extra["anonymous_items"] = True
        s.expect("function changeImage(){document.getElementById(")
        node = s.by_id(unquote(s.pop()))
        if node.get("image") != {"pending_image": True}:
            raise ValueError("missing pending image")
        s.expect(").src=")
        src = unquote(s.pop())
        node["image"] = fixture.replaced("img", dict(src=src), node["attrs"])
        s.expect("; }step_timeout(changeImage,0);function imageLoaded(){")
        s.read_check()
        s.expect("}")
    elif s.starts("test(function(){document.body.offsetTop;document.getElementById("):
        s.expect("test(function(){document.body.offsetTop;document.getElementById(")
        node = s.by_id(unquote(s.pop()))
        if node["tag"] != "input" or node["attrs"].get("type") != "text":
            raise ValueError("expected text input")
        s.expect(").value=")
        node["attrs"]["value"] = unquote(s.pop())
        s.expect(";")
        s.read_check()
        s.expect(";});")
    elif s.starts("document.body.offsetHeight;document.getElementById(") and "innerText" in program:
        extra["trailing_space"] = True
        s.expect("document.body.offsetHeight;document.getElementById(")
        node = s.by_id(unquote(s.pop()))
        s.expect(").innerText=")
        node["text"] = unquote(s.pop())
        s.expect(";")
        s.read_check()
        s.take(";")
    elif s.starts("checkLayout(") and "borderWidth" in program:
        s.read_check()
        selector = s.observations[0][0]
        s.expect(";for(abspos of document.querySelectorAll(")
        cls = unquote(s.pop())
        if not cls.startswith("."):
            raise ValueError("expected absolute targets")
        s.expect(")){abspos.style.borderWidth=")
        value = unquote(s.pop())
        for node in s.by_class(cls[1:]):
            style(node, "border-width", value)
        s.expect(";}checkLayout(")
        if unquote(s.pop()) != selector:
            raise ValueError("changed grid selector")
        s.expect(");")
        _finish(s)
        return [dict(nodes=ns, selector=selector, outer_grid=True, check_initial=True) for ns in (before, s.nodes)]
    else:
        return None
    _finish(s)
    return [dict(nodes=ns, selector=s.observations[0][0], **extra) for ns in (before, s.nodes)]
