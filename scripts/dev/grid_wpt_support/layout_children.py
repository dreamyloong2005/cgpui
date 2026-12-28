"""Static DOM snapshots for checkLayout tables that use child-node access."""
import re

from .layout_phases import style
from .layout_tables import CHECK, GRID, READY, size, size_assignments, table
from .parsing_literals import unquote

_GRID = "var gridElement = document.getElementById(gridElementID);"
_AUTO = "var autoFlowElement = document.getElementById(autoFlowElementID);"
_CREATE = 'var gridItem = document.createElement("div");'
_POSITION = "gridItem.style.gridColumn = position.column; gridItem.style.gridRow = position.row;"
_CHECK = 'checkLayout("#" + gridElementID, false);'
_REMOVE = "gridElement.removeChild(gridElement.firstChild);"


def _children(s, grid, count, whitespace):
    # Fixture flattens text between elements into one string with offsets.
    # Only consume a firstChild/nextSibling chain when it matches exactly.
    root = next(i for i, n in enumerate(s.nodes) if n is grid)
    indices = [i for i, n in enumerate(s.nodes) if n["parent"] == root]
    offsets = grid.get("offsets", [])
    if (len(indices) < count or len(indices) != len(offsets) or grid.get("has_comment")
            or grid["text"].strip() or bool(offsets[0]) != whitespace or
            any(a >= b for a, b in zip(offsets, offsets[1:count]))):
        raise ValueError("unexpected Grid sibling or whitespace structure")
    return indices


def _remove(s, grid, remove_leading_text):
    index = _children(s, grid, 1, True)[0]
    if any(node["parent"] == index for node in s.nodes):
        raise ValueError("non-leaf Grid removal")
    del s.nodes[index]
    for node in s.nodes:
        if node["parent"] > index:
            node["parent"] -= 1
    removed = grid["offsets"].pop(0)
    if remove_leading_text:
        grid["text"] = grid["text"][removed:]
        grid["offsets"] = [n - removed for n in grid["offsets"]]


def _place(s, node, position):
    column, row = s.fields(position, "column row")
    style(node, "grid-column", column)
    style(node, "grid-row", row)


def _append(s, grid, position, text="", sized=False):
    if not isinstance(text, str) or not re.fullmatch(r"[\w ]*", text):
        raise ValueError("non-text grid item insertion")
    root = next(i for i, n in enumerate(s.nodes) if n is grid)
    grid.setdefault("offsets", []).append(len(grid["text"]))
    node = dict(tag="div", attrs={}, parent=root, line=grid["line"], text=text)
    if sized:
        node["attrs"]["class"] = "sizedToGridArea"
        names = grid["attrs"].get("class", "").split()
        if "contentStart" not in names:
            names.append("contentStart")
        grid["attrs"]["class"] = " ".join(names)
    _place(s, node, position)
    s.nodes.append(node)
    return node


def _placement(s):
    s.expect('''function testPosition(position, size){
        gridItem = document.getElementsByClassName("grid")[0].firstChild;''')
    s.expect(_POSITION + size_assignments("gridItem", "size") + CHECK)
    grid = s.by_class("grid")[0]
    node = s.nodes[_children(s, grid, 1, False)[0]]
    s.expect("function updateGridItemPosition(){")
    while not s.take("}"):
        if s.starts(GRID):
            s.expect(GRID + 'gridElement.classList.add("differentNamedGridLines");')
            grid["attrs"]["class"] += " differentNamedGridLines"
            continue
        s.expect("testPosition")
        position, dimensions = s.args(2)
        _place(s, node, position)
        size(node, *s.fields(dimensions, "width height"))
        s.check(".grid")
    s.expect(READY + "updateGridItemPosition(); done(); })")
    s.done = True


def _auto(s, addition):
    if addition:
        s.expect("function testAddition(gridElementID, position, autoFlowElementID, size){")
        s.expect(_GRID + _CREATE + """gridItem.style.gridRow = position.row;
            gridItem.style.gridColumn = position.column; gridElement.appendChild(gridItem);""" + _AUTO)
        s.expect(size_assignments("autoFlowElement", "size") + 'checkLayout("#" + autoFlowElementID,false); }')
        rows = table(s, "testAddition", "testAdditions", 4)
    else:
        s.expect("function testRemoval(gridElementID, autoFlowElementID, size){")
        s.expect(_GRID + _AUTO + _REMOVE + _REMOVE + size_assignments("autoFlowElement", "size") + _CHECK + "}")
        rows = table(s, "testRemoval", "testRemovals", 3)
    for name, *position, target, dimensions in rows:
        grid = s.by_id(name)
        if addition:
            _append(s, grid, position[0])
        else:
            _remove(s, grid, True)
        size(s.by_id(target), *s.fields(dimensions, "width height"))
        s.check("#" + (target if addition else name))


def _sizing(s, addition):
    if addition:
        entry, helper = "updateImplicitGridColumn", "testPosition"
        s.expect("function testPosition(gridElementID,content,position,size){" + _CREATE)
        s.expect('gridItem.classList.add("sizedToGridArea"); gridItem.innerHTML = content;')
        s.expect(_POSITION + size_assignments("gridItem", "size") + _GRID)
        s.expect('gridElement.classList.add("contentStart"); gridElement.appendChild(gridItem);' + _CHECK)
    else:
        entry, helper = "testRemovals", "testRemoval"
        s.expect("function testRemoval(gridElementID,size1,size2,size3){" + _GRID)
        s.expect("""var gridItem1 = gridElement.firstChild.nextSibling;
             var gridItem2 = gridItem1.nextSibling.nextSibling;
             var gridItem3 = gridItem2.nextSibling.nextSibling;""")
        for phase in range(1, 4):
            if phase > 1:
                s.expect(f"gridElement.removeChild(gridItem{phase - 1});")
            for i in range(phase, 4):
                s.expect(size_assignments(f"gridItem{i}", f"size{phase}"))
            s.expect(_CHECK)
    s.expect("} function " + entry + "(){")
    while s.take(helper):
        name, *values = s.args(4)
        grid = s.by_id(name)
        if addition:
            text, position, dimensions = values
            node = _append(s, grid, position, text, True)
            size(node, *s.fields(dimensions, "width height"))
            s.check("#" + name)
        else:
            nodes = [s.nodes[i] for i in _children(s, grid, 3, True)[:3]]
            for i, dimensions in enumerate(values):
                if i:
                    _remove(s, grid, False)
                for node in nodes[i:]:
                    size(node, *s.fields(dimensions, "width height"))
                s.check("#" + name)
    s.expect('done(); } window.addEventListener("load", ()=>{document.fonts.ready.then(' + entry + ');});')
    s.done = True


def _tracks(s):
    s.expect("function testLayout(gridElementID, gridTracks, size, last = false){" + _GRID)
    s.expect("""gridElement.style.gridTemplateColumns = gridTracks.columns;
        gridElement.style.gridTemplateRows = gridTracks.rows;
        var gridItem = gridElement.firstChild.nextSibling;""")
    s.expect(size_assignments("gridItem", "size"))
    s.expect('checkLayout("#" + gridElementID, last); } function updateRowsColumns(){')
    while s.take("testLayout"):
        s.expect("(")
        name = unquote(s.pop())
        s.expect(",")
        columns, rows = s.fields(s.value(0), "columns rows")
        s.expect(",")
        dims = s.fields(s.value(0), "width height")
        last = s.take(",")
        if last:
            s.expect("true")
        s.expect(");")
        grid = s.by_id(name)
        style(grid, "grid-template-columns", columns)
        style(grid, "grid-template-rows", rows)
        size(s.nodes[_children(s, grid, 1, True)[0]], *dims)
        s.check("#" + name, last)
    s.expect("}" + READY + "updateRowsColumns(); })")


def changes(s):
    if s.starts("function testPosition(position"):
        _placement(s)
    elif s.starts("function testLayout"):
        _tracks(s)
    elif s.starts("function testAddition") or s.starts("function testRemoval(gridElementID,autoFlowElementID"):
        _auto(s, s.starts("function testAddition"))
    else:
        _sizing(s, s.starts("function testPosition"))
