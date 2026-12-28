"""WPT's automatic-minimum helpers with static Ahem grid items."""
import re

from .boxes import px, text_run
from .definition_sources import Source, Statements
from .harness_boxes import grid_style
from .parsing_cases import case, unsupported
from .parsing_literals import unquote


class Minima(Source):
    def handle_starttag(self, tag, attrs):
        # Both upstream fixtures have a duplicate closing quote. HTMLParser
        # exposes it as a nameless-value '"' attribute, not part of the class.
        super().handle_starttag(tag, [pair for pair in attrs if pair != ('"', None)])


def _item(source, node, em):
    s = source.style(node)
    if node.children or s.keys() - {"width", "height", "min-width", "min-height", "grid-column",
                                    "grid-row", "padding", "border", "background-color"}:
        raise ValueError("unknown automatic-minimum child style")
    box = dict(declarations=grid_style(s, True))
    if node.text.strip():
        if not re.fullmatch("[X \0]+", node.text):
            raise ValueError("unsupported Ahem content")
        box.update(text_run(node.text, {"font-family": "Ahem", "font-size": em, "line-height": em}))
    border = 0
    if "border" in s:
        size, style, _ = s["border"].split()
        if style != "solid":
            raise ValueError("unsupported border")
        border = px(size)
    padding = [px(t) for t in s.get("padding", "0px").split()]
    if len(padding) not in (1, 2, 3, 4):
        raise ValueError("invalid padding")
    top = padding[0]
    right = padding[1] if len(padding) > 1 else top
    bottom = padding[2] if len(padding) > 2 else top
    left = padding[3] if len(padding) > 3 else right
    for side, width in zip(("top", "right", "bottom", "left"), (top, right, bottom, left), strict=True):
        if border + width:
            box["padding_" + side] = width + border
    for axis, edges in (("width", left + right), ("height", top + bottom)):
        if axis in s:
            box[axis] = px(s[axis])
        value = s.get("min-" + axis)
        if value is None:
            continue
        if value == "max-content":
            # The native block measurement depends on the fitted column,
            # including the item's padding and border. Pass the declaration.
            decl = f"min-{axis}:max-content"
            box["declarations"] = ";".join(filter(None, [box["declarations"], decl]))
        else:
            box["min_" + axis] = px(value) + edges + 2 * border
    return box


def _grid(source, target, display):
    root = source.ids[target]
    parent = source.style(source.parents[target])
    style = source.style(root)
    if (parent.keys() - {"width", "height"} or root.text.strip() or not source.ahem or
            style.get("display") != display or style.keys() - {"display", "grid-template-columns",
            "grid-template-rows", "height", "width", "font", "background-color"}):
        raise ValueError("unknown automatic-minimum formatting context")
    font = re.fullmatch(r"(\d+px)/1 Ahem", style.get("font", ""))
    if not font:
        raise ValueError("unsupported automatic-minimum font")
    context = {}
    if "width" in parent:
        context["available_width"] = px(parent["width"])
    for axis in ("width", "height"):
        if axis in style:
            context[axis] = px(style[axis])
    if "width" not in context and "available_width" not in context:
        raise ValueError("unknown automatic-minimum available width")
    return dict(context=context, declarations=grid_style(style),
                children=[_item(source, node, font[1]) for node in root.children])


def minima(path, *, source_type=Minima, display="grid"):
    source = source_type(path)
    (line, code), = source.scripts
    script = Statements(code, line)
    script.expect("function")
    helper = script.pop()
    axis = {"testGridColumnsValues": "Column", "testGridRowsValues": "Row"}[helper]
    prop = "grid-template-" + axis.lower() + "s"
    script.expect(f"""(id, computed{axis}Value) {{
        assert_equals(window.getComputedStyle(document.getElementById(id))
                      .getPropertyValue('{prop}'), computed{axis}Value);
    }}
    setup({{explicit_done:true}});
    document.fonts.ready.then(()=>{{""")
    while script.take("test"):
        script.expect("(()=>{")
        while script.take(helper):
            line = script.lines[script.pos - 1]
            script.expect("(")
            target, expected = script.sequence(")")
            script.expect(";")
            try:
                yield case(line, "resolved", **_grid(source, target, display), property=prop, expected=expected)
            except ValueError as exc:
                yield unsupported(line, str(exc), property=prop, expected=expected)
        script.expect("},")
        unquote(script.pop())
        script.expect(");")
    script.expect("done();});")
    if script.pos != len(script.tokens):
        raise ValueError("unexpected trailing automatic-minimum test")
