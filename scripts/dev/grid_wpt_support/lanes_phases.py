"""Inert document snapshots for literal Grid Lanes checkLayout mutations.

Only the exact helper bodies below are accepted. This checks the native
layout at each authored phase, not JS execution or live invalidation.
"""
import re

from .fixtures import Fixture
from .layout_phases import Stages, metric, style
from .parsing_literals import unquote


class Document(Fixture):
    def handle_starttag(self, tag, attrs):
        if (any(key.startswith("on") for key, _ in attrs) or
                (tag == "script" and dict(attrs).keys() - {"src"}) or
                any(s.strip() for s in self.scripts)):
            raise ValueError("expected a single trailing inline lane driver")
        super().handle_starttag(tag, attrs)


def templates(s):
    columns = s.starts("function testLayout(gridElementID, columns")
    axis, size = ("columns", "width") if columns else ("rows", "height")
    expected = "expected" + size.title()
    s.expect(f'''function testLayout(gridElementID,{axis},{expected},last=false){{
               var gridLanesElement = document.getElementById(gridElementID);
               gridLanesElement.style.gridTemplate{axis.title()} = {axis};
               var gridLanesItem = gridLanesElement.children[0];
               gridLanesItem.setAttribute("data-expected-{size}",{expected});
               checkLayout("#" + gridElementID,last);
               }} function update{axis.title()}() {{''')
    while s.take("testLayout"):
        name, tracks, value = s.args(3)
        if not isinstance(name, str):
            raise ValueError("nonliteral grid id")
        target = s.by_id(name)
        index = s.nodes.index(target)
        child = next((n for n in s.nodes if n["parent"] == index), None)
        if target["parent"] != -1 or not child:
            raise ValueError("missing template mutation target")
        style(target, "grid-template-" + axis, tracks)
        metric(child, "data-expected-" + size, value)
        s.check("#" + name)
    s.expect(f"done(); }} update{axis.title()}();")
    s.done = True


def target(s):
    s.expect("document.getElementById(")
    node = s.by_id(unquote(s.pop()))
    s.expect(")")
    return node


def attribute(s, node):
    s.expect(".setAttribute")
    key, value = s.args(2)
    metric(node, key, value)


def edit_children(s):
    insert = s.starts("function testInsertChild()")
    entry = "testInsertChild" if insert else "testRemoveChild"
    s.expect(f"function {entry}() {{")
    s.read_check()
    s.expect(";")
    if insert:
        s.expect('var newItem = document.createElement("div"); newItem.id =')
        name = unquote(s.pop())
        s.expect("; newItem.style.cssText =")
        css = unquote(s.pop())
        s.expect("; var grid =")
        root = target(s)
        s.expect("; grid.insertBefore(newItem,")
        sibling = target(s)
        s.expect(");")
        if root is not s.nodes[0] or sibling["parent"] != 0 or any(
                n["attrs"].get("id") == name for n in s.nodes):
            raise ValueError("invalid lane insertion")
        node = dict(tag="div", text="", line=root["line"], parent=0, attrs={"id": name, "style": css})
        s.nodes.insert(s.nodes.index(sibling), node)
    else:
        node = target(s)
        if node["parent"] != 0:
            raise ValueError("expected a lane leaf removal")
        s.expect(".remove();")
        s.nodes.remove(node)
    while s.starts("document"):
        attribute(s, target(s))
    s.read_check()
    s.expect(f"; }} {entry}();")


def positions(s):
    intrinsic = s.starts("function setExpected")
    helper, row, leaf = ("setExpected", "d", "el") if intrinsic else ("setItems", "data", "item")
    s.expect(f'''function {helper}(itemsData) {{
               for(var {row} of itemsData) {{
                 var {leaf}=document.getElementById({row}.id);''')
    size = "width" if s.starts(f'{leaf}.setAttribute("data-expected-width"') else "height"
    s.expect(f'''{leaf}.setAttribute("data-expected-{size}", {row}.{size});
                 {leaf}.setAttribute("data-offset-x", {row}.x);
                 {leaf}.setAttribute("data-offset-y", {row}.y);
               }} }} function''')
    entry = s.pop()
    if not re.fullmatch(r"test[A-Za-z]+", entry):
        raise ValueError("invalid lane test function")
    var = "item" if intrinsic else "gridLanes"
    s.expect(f"() {{ var {var} =")
    owner = target(s)
    s.expect(";")
    fields = {"width": "width", "gridLanesDirection": "grid-lanes-direction",
              **{"gridTemplate" + key.title(): "grid-template-" + key for key in ("rows", "columns", "areas")}}
    while not s.done:
        if s.take(helper):
            rows, = s.args(1)
            if not isinstance(rows, list):
                raise ValueError("expected literal lane positions")
            for data in rows:
                name, breadth, x, y = s.fields(data, f"id {size} x y")
                node = s.by_id(name)
                metric(node, "data-expected-" + size, breadth)
                metric(node, "data-offset-x", x)
                metric(node, "data-offset-y", y)
        elif s.starts("checkLayout"):
            s.read_check()
            s.expect(";")
        elif s.starts("document"):
            node = target(s)
            s.expect(".style.gridArea =")
            style(node, "grid-area", unquote(s.pop()))
            s.expect(";")
        else:
            s.expect(var)
            if s.starts(".setAttribute"):
                attribute(s, owner)
                continue
            s.expect(".style.")
            key = s.pop()
            if key not in fields:
                raise ValueError("unsupported lane style mutation")
            s.expect("=")
            style(owner, fields[key], unquote(s.pop()))
            s.expect(";")
    s.expect(f"}} {entry}();")


def stages(fixture):
    if (fixture.changes or any(fixture.document_attrs.values()) or not fixture.nodes or
            sum(bool(s.strip()) for s in fixture.scripts) != 1 or
            any(n["text"].strip() or n["tag"] != "div" or
                n["parent"] >= 0 and fixture.nodes[n["parent"]]["parent"] != -1 for n in fixture.nodes)):
        raise ValueError("expected flat grid-lanes snapshots")
    s = Stages(fixture.scripts, fixture.nodes)
    s.expect("setup({explicit_done:true});")
    if s.starts("function testLayout("):
        templates(s)
    elif any(n["parent"] != 0 for n in s.nodes[1:]):
        raise ValueError("expected one lanes mutation target")
    elif s.starts("function setItems") or s.starts("function setExpected"):
        positions(s)
    else:
        edit_children(s)
    if not s.done or s.pos != len(s.tokens) or not s.observations:
        raise ValueError("incomplete or additional lane mutation statements")
    return s.observations
