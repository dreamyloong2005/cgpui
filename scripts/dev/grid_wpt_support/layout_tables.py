"""Decode table-driven WPT checkLayout helpers, matching the full helper body."""
from .layout_phases import metric, style

READY = "document.fonts.ready.then(()=>{"
GRID = 'var gridElement = document.getElementsByClassName("grid")[0];'
CHECK = 'checkLayout(".grid", false); }'
ITEMS = ("firstGridItem", "secondGridItem", "thirdGridItem")
TRACKS = ("Rows", "Columns", "Areas")


def size_assignments(name, data):
    return (f'{name}.setAttribute("data-expected-width", {data}.width);'
            f'{name}.setAttribute("data-expected-height", {data}.height);')


def offsets(name, x, y):
    return f'{name}.setAttribute("data-offset-x", {x});{name}.setAttribute("data-offset-y", {y});'


def size(node, width, height):
    metric(node, "data-expected-width", width)
    metric(node, "data-expected-height", height)


def rect(node, width, height, x, y):
    size(node, width, height)
    metric(node, "data-offset-x", x)
    metric(node, "data-offset-y", y)


def table(s, helper, entry, fields, setup=False):
    s.expect(f"function {entry}() {{")
    while not s.starts("done") and not s.starts("}"):
        if s.starts("checkLayout"):
            s.read_check()
            s.expect(";")
        else:
            s.expect(helper)
            yield s.args(fields)
    if setup:
        s.expect("done(); } setup({explicit_done:true});" + READY + entry + "(); })")
    else:
        s.expect("}" + READY + entry + "(); done(); })")
    s.done = True


def order_or_tracks(s):
    order = s.starts("function testGridItemsOrder")
    if order:
        helper, entry, changes = "testGridItemsOrder", "testChangingGridItemsOrder", ()
    else:
        helper, entry = "testGridDefinitions", "testChangingGridDefinitions"
        areas = s.starts("function testGridDefinitions(gridTemplateRows,gridTemplateColumns,gridTemplateAreas")
        changes = TRACKS if areas else TRACKS[:2]
    params = ["gridTemplate" + x for x in changes] + [n + "Data" for n in ITEMS]
    s.expect(f"function {helper}({','.join(params)}) {{")
    grid = s.by_class("grid")[0]
    if changes:
        s.expect(GRID)
        for key in changes:
            s.expect(f"gridElement.style.gridTemplate{key} = gridTemplate{key};")
    for name in ITEMS:
        s.expect(f'var {name} = document.getElementById("{name}");')
        if order:
            s.expect(f"{name}.style.order = {name}Data.order;")
        s.expect(size_assignments(name, name + "Data"))
        s.expect(offsets(name, name + "Data.x", name + "Data.y"))
    s.expect(CHECK)
    for args in table(s, helper, entry, len(params), not order):
        for key, value in zip(changes, args):
            style(grid, "grid-template-" + key.lower(), value)
        for name, data in zip(ITEMS, args[len(changes):], strict=True):
            node = s.by_id(name)
            if order:
                s.fields(data, "order width height x y")
                style(node, "order", data.pop("order"))
            rect(node, *s.fields(data, "width height x y"))
        s.check(".grid")


def flow(s):
    s.expect("function testGrid(flow,positionAndSize){" + GRID + '''
             gridElement.style.gridAutoFlow = flow;
             var gridItem = document.getElementById("autoItem");''')
    s.expect(offsets("gridItem", "positionAndSize.offsetX", "positionAndSize.offsetY"))
    s.expect(size_assignments("gridItem", "positionAndSize") + CHECK)
    for value, data in table(s, "testGrid", "updateAutoFlow", 2):
        style(s.by_class("grid")[0], "grid-auto-flow", value)
        rect(s.by_id("autoItem"), *s.fields(data, "width height offsetX offsetY"))
        s.check(".grid")


def single(s):
    if s.starts("function updateAlignmentAndCheckLayout"):
        s.expect('''function updateAlignmentAndCheckLayout(){
            let item = document.getElementById("item");
            item.style.alignSelf = "center"; item.style.justifySelf = "center";
            checkLayout('.grid'); } updateAlignmentAndCheckLayout()''')
        for key in ("align-self", "justify-self"):
            style(s.by_id("item"), key, "center")
        s.nodes[0]["viewport_body"] = True
    elif s.starts("function changeGridTrackSizesAndCheckLayout"):
        s.expect('''function changeGridTrackSizesAndCheckLayout(){
            var grid = document.getElementsByClassName("grid")[0]; grid.offsetLeft;
            grid.style.gridTemplateColumns = "100px 300px";
            grid.style.gridTemplateRows = "50px 150px"; checkLayout('.grid'); }
            changeGridTrackSizesAndCheckLayout()''')
        grid = s.by_class("grid")[0]
        style(grid, "grid-template-columns", "100px 300px")
        style(grid, "grid-template-rows", "50px 150px")
    elif s.starts('"use strict";'):
        s.expect('''"use strict"; let grid = document.getElementById("grid");
            let item = document.getElementById("item");
            let item_offset = item.offsetLeft;
            grid.style.gridTemplateColumns = "1fr [start] auto [end]";
            item_offset = item.offsetLeft; checkLayout("#item");''')
        s.by_id("item")
        style(s.by_id("grid"), "grid-template-columns", "1fr [start] auto [end]")
        s.nodes[0]["viewport_body"] = True
        s.check("#item", True)
        return
    elif s.starts("function addRemoveItem"):
        # The inserted child is gone before the only checkLayout call.
        s.expect('''function addRemoveItem(){ var gridItem = document.createElement("div");
            gridItem.style.width = "100px"; gridItem.style.height = "100px";
            gridItem.style.backgroundColor = "red";
            var gridElement = document.getElementById("dynamicGrid");
            gridElement.appendChild(gridItem); gridElement.removeChild(gridItem); }
            setup({explicit_done:true}); function doTest(){addRemoveItem(); checkLayout(".grid");}
            document.fonts.ready.then(()=>{doTest();})''')
        s.by_id("dynamicGrid")
    elif s.starts("function runTest"):
        s.expect('''function runTest(){ document.body.offsetTop;
            document.body.style.width = "99%"; document.body.offsetTop;
            document.body.style.width = "100%"; checkLayout('.grid'); }
            document.fonts.ready.then(()=>{runTest();})''')
        # This stage is the final 100% body width, not the temporary
        # flush. Require a simple full-viewport body in geometry.collect.
        if not s.nodes:
            raise ValueError("missing checkLayout tree")
        s.nodes[0]["viewport_body"] = True
    else:
        raise ValueError("unsupported dynamic checkLayout helper or additional JS assertions")
    s.check(".grid", True)


def read(s):
    if s.starts("function testGrid("):
        flow(s)
    elif s.starts("function testGridItemsOrder") or s.starts("function testGridDefinitions"):
        order_or_tracks(s)
    elif s.starts("function setGridTemplate"):
        from .layout_templates import definitions
        definitions(s)
    elif any(s.starts("function " + name) for name in ("testPosition", "testAddition",
                                                       "testRemoval", "testLayout")):
        from .layout_children import changes
        changes(s)
    else:
        single(s)
