"""Literal track/size tables in grid-definition's checkLayout fixtures."""
from .layout_phases import style
from .layout_tables import CHECK, READY, offsets, rect, size_assignments


def _setter(s, decl, helper, node, first, second):
    s.expect(f"""function {helper}(id, {first}, {second}){{
              {decl} {node} = document.getElementById(id);
              {node}.style.{first} = {first}; {node}.style.{second} = {second}; }}""")


def _observe(s, decl, node, data):
    s.expect(f"{decl} {node} = document.getElementById({data}.id);")
    s.expect(size_assignments(node, data))
    s.expect(offsets(node, data + ".x", data + ".y"))


def definitions(s):
    changes = {"setGridTemplate": ("grid-template-rows", "grid-template-columns")}
    s.expect("function setGridTemplate(id, gridTemplateRows, gridTemplateColumns){")
    decl = s.pop()
    if decl not in ("let", "var"):
        raise ValueError("unknown Grid template helper")
    s.expect("""gridElement = document.getElementById(id);
             gridElement.style.gridTemplateRows = gridTemplateRows;
             gridElement.style.gridTemplateColumns = gridTemplateColumns; }""")
    variadic = decl == "let"
    array = s.starts("function setItemSize")
    observation = "testGridDefinitions"
    if variadic:
        _setter(s, decl, "setGridSize", "gridElement", "width", "height")
        _setter(s, decl, "setGridItemPlacement", "gridItem", "gridRow", "gridColumn")
        changes["setGridSize"] = ("width", "height")
        changes["setGridItemPlacement"] = ("grid-row", "grid-column")
        s.expect("""function testGridDefinitions(...gridItemDataList){
                 for(let gridItemData of gridItemDataList){""")
        _observe(s, decl, "gridItem", "gridItemData")
        s.expect("}")
    elif array:
        _setter(s, decl, "setItemSize", "gridElement", "width", "height")
        changes["setItemSize"] = ("width", "height")
        s.expect("""function testGridDefinitions(gridItemsData){
            var length = gridItemsData.length;
            for (i = 0; i < length; ++i) {""")
        _observe(s, decl, "item", "gridItemsData[i]")
        s.expect("}")
    else:
        observation = "testGridItemDefinitions"
        s.expect("function testGridItemDefinitions(gridItemData){")
        _observe(s, decl, "item", "gridItemData")
    s.expect(CHECK)
    if not variadic:
        s.expect("function testChangingGridDefinitions(){")
    while not s.take("done"):
        name = s.pop()
        if name in changes:
            target, *values = s.args(3)
            node = s.by_id(target)
            for key, value in zip(changes[name], values, strict=True):
                style(node, key, value)
        elif array and name == "var":
            s.expect("""grid = document.getElementById('grid1');
                     grid.className = grid.className.replace('max-content', 'min-content');""")
            attrs = s.by_id("grid1")["attrs"]
            attrs["class"] = attrs.get("class", "").replace("max-content", "min-content", 1)
        elif name == observation:
            items = s.args(None if variadic else 1)
            if array:
                items = items[0]
            if not isinstance(items, list) or not items:
                raise ValueError("expected nonempty Grid item table")
            for item in items:
                target, *metrics = s.fields(item, "id width height x y")
                rect(s.by_id(target), *metrics)
            s.check(".grid")
        else:
            raise ValueError("unknown Grid definition statement")
    s.expect("();")
    if array:
        s.expect('} window.addEventListener("load", testChangingGridDefinitions, false);')
    elif not variadic:
        s.expect("}" + READY + "testChangingGridDefinitions(); })")
    s.done = True
