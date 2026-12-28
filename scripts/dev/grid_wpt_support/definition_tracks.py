"""Spanning track-list helpers with explicit intrinsic and minimum inputs."""
import re

from .boxes import px, text_run
from .definition_sources import Source, Statements
from .harness_boxes import grid_style
from .parsing_cases import TRACKS, case
from .parsing_literals import unquote


class Tracks(Source):
    generated = True


def _preamble(script, lane):
    single = script.take("const")
    labels = asymmetric = False
    if single:
        script.expect('item = document.getElementById("item");')
        labels = script.take("let")
        if labels:
            script.expect('testset = "unlabeled";')
        script.expect("function checkTrackSizes(span, trackList,")
        if lane:
            argument = "expected" if labels else ("expectedCols" if lane == "column" else "expectedRows")
            script.expect(argument + ") { item.style.grid" + lane.title() + " = `span ${span}`;")
            script.expect(f'TestingUtils.testGridTemplate{lane.title()}s("grid-lanes", trackList, {argument}')
            script.expect(", testset); }" if labels else "); }")
            if not labels:
                script.expect("setup({explicit_done:true}); document.fonts.ready.then(()=>{")
            return True, labels, not labels
        asymmetric = script.take("expectedCols")
        script.expect(", expectedRows) {" if asymmetric else "expected) {")
        script.expect("item.style.gridColumn = item.style.gridRow = `span ${span}`;")
        if asymmetric:
            script.expect("if (!expectedRows) { expectedRows = expectedCols; }")
    else:
        if lane:
            raise ValueError("expected a single spanning lane item")
        script.expect("function checkTrackSizes(trackList, expected) {")
    script.expect('TestingUtils.testGridTemplateColumnsRows("grid", trackList, trackList,')
    script.expect("expectedCols, expectedRows" if asymmetric else "expected, expected")
    if labels:
        script.expect(", testset")
    script.expect("); }")
    if asymmetric:
        script.expect("setup({explicit_done:true}); document.fonts.ready.then(()=>{")
    return single, labels, asymmetric


def _item(source, node, font):
    style = source.style(node)
    if (node.children or style.keys() - {"background", "grid-column", "grid-row",
                                        "width", "height", "min-width", "min-height"}):
        raise ValueError("unsupported spanning item style")
    child = dict(declarations=grid_style(style, True))
    for prop in ("width", "height", "min-width", "min-height"):
        if prop in style:
            child[prop.replace("-", "_")] = px(style[prop])
    if node.text.strip():
        m = re.fullmatch(r"(\d+px)/1 Ahem", font)
        if not source.ahem or not m or not re.fullmatch("[A-Z \0]+", node.text):
            raise ValueError("unsupported spanning item text")
        child.update(text_run(node.text, {"font-family": "Ahem", "font-size": m[1],
                                          "line-height": m[1]}))
    if node.attrs.get("id") == "item" and "#item::before" in source.rules:
        # One fixed block contributes its outer dimensions to the item's
        # intrinsic sizes without making the item's preferred size definite.
        pseudo = source.rules["#item::before"].copy()
        w, h = px(pseudo.pop("width")), px(pseudo.pop("height"))
        if node.text.strip() or pseudo != {"content": '""', "display": "block"}:
            raise ValueError("unsupported generated content")
        child.update(min_content=w, max_content=w, line_height=h)
    return child


def extract(source, *, lane=None):
    (line, code), = source.scripts
    script = Statements(code, line)
    single, labels, wrapped = _preamble(script, lane)
    if labels and "#item::before" not in source.rules:
        raise ValueError("missing generated block")
    name = "grid-lanes" if lane else "grid"
    style = source.target(name)
    if (not source.helper or style.get("display") != name or
            style.keys() - {"display", "width", "height", "font", "border", "grid-template-areas"}
            or style.get("border", "solid") != "solid"):
        raise ValueError("unknown track span fixture")
    root = source.ids[name]
    if (root.text.strip() or (single and (len(root.children) != 1 or
                                         root.children[0] is not source.ids["item"]))):
        raise ValueError("invalid spanning item target")
    # A solid border outside the definite content box does not reduce its tracks.
    context = dict(width=px(style["width"]), height=px(style["height"]))
    children = [_item(source, node, style.get("font", "")) for node in root.children]
    writes = []
    while script.pos < len(script.tokens):
        line = script.lines[script.pos]
        if wrapped and script.take("done"):
            script.expect("(); });")
            if script.pos != len(script.tokens):
                raise ValueError("extra track test statements")
            return
        if labels and script.take("testset"):
            script.expect("=")
            unquote(script.pop())
            script.expect(";")
            continue
        if labels and script.take("item"):
            script.expect(".style.")
            key = {"minWidth": "min_width", "minHeight": "min_height"}[script.pop()]
            script.expect("=")
            value = unquote(script.pop())
            script.expect(";")
            # The authored min-content here is the fixed ::before block's width.
            children[0][key] = (children[0]["min_content"] if key == "min_width" and
                                value == "min-content" else px(value))
            continue
        if not single and script.take("document"):
            script.expect('.getElementById("grid").style.gridTemplateAreas =')
            value = script.pop()
            if not re.fullmatch(r'`[\s".a-z]+`', value):
                raise ValueError("nonliteral grid-template-areas")
            writes.append("grid-template-areas:" + value[1:-1])
            script.expect(";")
            continue
        script.expect("checkTrackSizes(")
        args = script.sequence(")")
        script.expect(";")
        items = [child.copy() for child in children]
        if single:
            span = args.pop(0)
            if type(span) is not int or span <= 0:
                raise ValueError("invalid span")
            axes = (lane,) if lane else ("column", "row")
            items[0]["declarations"] = ";".join(f"grid-{axis}:span {span}" for axis in axes)
        track, columns, *rows = args
        if (not isinstance(track, str) or not track or any(c in track for c in ";!\x1e\0")
                or len(rows) > int(wrapped and not lane)):
            raise ValueError("unexpected track arguments")
        tracks = (f"grid-template-{lane}s",) if lane else TRACKS
        writes.extend(f"{key}:{track}" for key in tracks)
        values = (columns,) if lane else (columns, rows[0] if rows else columns)
        for key, expected in zip(tracks, values, strict=True):
            if not expected:
                raise ValueError("missing track expectation")
            yield case(line, "assigned", grid_style(style), key, expected,
                       to="\x1e".join(writes), underlying="resolved",
                       context=context, children=items)
    if wrapped:
        raise ValueError("missing done()")
