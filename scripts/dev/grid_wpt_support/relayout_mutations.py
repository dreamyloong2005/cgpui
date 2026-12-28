"""Read the two digest-checked body reflow programs; no browser or JS."""
import re

from . import boxes
from .definition_sources import Statements
from .fixtures import Fixture as Html
from .parsing_cases import case
from .parsing_fixtures import Fixture, properties
from .parsing_literals import unquote


def _mutations(source):
    (line, mutation), (probe, test) = source.scripts
    script = Statements(mutation, line)
    script.expect("function mutateContent(){")
    actions = []
    while not script.take("}"):
        script.expect("document.getElementById(")
        key = unquote(script.pop())
        script.expect(").")
        if script.take("style"):
            script.expect(".")
            prop = script.pop()
        else:
            script.expect("innerHTML+")
            prop = "innerHTML"
        script.expect("=")
        actions.append((source.ids[key], prop, unquote(script.pop())))
        script.expect(";")
    if script.pos != len(script.tokens):
        raise ValueError("unexpected Grid mutation helper")
    script = Statements(test, probe)
    script.expect('''setup({explicit_done:true});
        document.fonts.ready.then(()=>{
          document.body.offsetHeight; mutateContent(); document.body.offsetHeight;
          let tests=document.querySelectorAll(".test");
          tests.forEach((element)=>{test(function(){
            let expectedHeight=element.getAttribute("data-expected-height");''')
    line = script.lines[script.pos]
    script.expect('''assert_equals(element.offsetHeight,Number(expectedHeight),"height");
        }); }); done(); })''')
    if script.pos != len(script.tokens):
        raise ValueError("unexpected Grid mutation assertions")
    return line, actions


def _frame(source, block, action):
    target, prop, value = action
    parent = source.style(block)
    if "display" in parent:
        root, parent = block, {}
    else:
        root, = block.children
    grid = source.style(root)
    item, = root.children
    font = re.fullmatch(r"([1-9]\d?)px/1 Ahem", grid.get("font", ""))
    if (not font or grid.get("display") != "grid" or item.children or source.style(item)
            or set(parent) - {"width", "height"} or not re.fullmatch("[x ]+", item.text)):
        raise ValueError("unsupported extrinsically sized grid or content")
    em = font[1] + "px"
    text_style = {"font-family": "Ahem", "font-size": em, "line-height": em}
    width = boxes.px(parent.get("width", "784px"))
    frame = dict(template=boxes.template(grid), frame_width=width,
                 children=[boxes.text_run(item.text, text_style)])
    if grid["height"].endswith("%"):
        frame.update(height_percent=float(grid["height"][:-1]), frame_height=boxes.px(parent["height"]))
    else:
        frame.update(frame_height=boxes.px(grid["height"]))
    expected = item.attrs.get("data-expected-height")
    templates = {"gridTemplateRows": "grid-template-rows", "gridTemplateColumns": "grid-template-columns",
                 "alignItems": "align-items"}
    if prop == "width" and target is block and parent:
        frame.update(new_width=boxes.px(value))
        op = "constraints"
    elif prop == "height" and ((target is root and "height_percent" not in frame)
                               or (target is block and parent and "height_percent" in frame)):
        frame.update(new_height=boxes.px(value))
        op = "constraints"
    elif prop in templates and target is root:
        frame.update(declarations=boxes.template({**grid, templates[prop]: value}))
        op = "template"
    elif prop == "innerHTML" and target is item and re.fullmatch(r"[ x]+", value):
        frame["children"].append(boxes.text_run(item.text + value, text_style))
        op = "text"
    elif prop == "innerHTML" and target is root and not item.attrs:
        inserted = re.fullmatch(r"<div class='test' data-expected-height='(\d+)'>([x ]+)</div>", value)
        if not inserted:
            raise ValueError("expected a single inserted test item")
        expected = inserted[1]
        frame["children"].append(boxes.text_run(inserted[2], text_style))
        op = "inner-html"
    else:
        raise ValueError("unsupported target or mutation")
    if not expected or not expected.isdecimal() or (op != "inner-html" and item.attrs.get("class") != "test"):
        raise ValueError("missing authored height check")
    return frame, op, expected


def extrinsic(path):
    source = Fixture(path)
    line, actions = _mutations(source)
    frames, operations, heights = [], [], []
    # This program mutates each grid once, in document order. The frame
    # holds the initial child run, plus optional replacement text, never
    # any expected height. One request preserves the two document flushes.
    for block, action in zip(source.stack[0].children, actions, strict=True):
        frame, change, height = _frame(source, block, action)
        frames.append(frame)
        operations.append(change)
        heights.append(height)
    if not heights:
        raise ValueError("missing mutation assertions")
    return case(line, "relayout", property="mutations", phases=2,
                to="\x1e".join(operations), children=frames, expected=" ".join(heights),
                assertions=len(heights), measurement="offsetHeight")


class _Body(Html):
    def handle_data(self, data):
        if not self.special and not self.stack and data.strip():
            self.text = getattr(self, "text", "") + data
        super().handle_data(data)


def crash(path):
    source = _Body(path, path.parent)
    body = properties(source.document_attrs["body"]["style"])
    item, = source.nodes
    if (body.get("display") != "inline-grid" or body.get("align-items") != "end"
            or properties(item["attrs"]["style"]) != {"border-top-color": "inherit"}
            or item["tag"] != "div" or item["text"].strip() or source.text.strip() != "text"):
        raise ValueError("unexpected anonymous text crash trigger")
    code, = source.scripts
    script = Statements(code, 1)
    script.expect("""test(()=>{document.body.offsetTop;
        document.body.style.alignItems='';document.body.offsetTop;
        },'The renderer should not crash.');""")
    if script.pos != len(script.tokens):
        raise ValueError("unexpected crash assertion")
    initial = boxes.template(body)
    del body["align-items"]
    return case(item["line"], "relayout", initial, "mutations", "no crash",
                context=dict(anonymous_text=1), phases=2, underlying=source.text.strip(),
                to=boxes.template(body), measurement="layout after align-items removal")
