"""Translate literal Grid self-alignment testharness assertions, without running JS.

Only static one-item grids, class rules, an inline placement, and the two
audited DOMRect helper bodies (or a dataset loop) are supported.
"""
from pathlib import Path
import re

from . import boxes
from .definition_sources import Statements
from .parsing_cases import case, unsupported
from .parsing_fixtures import Fixture
from .parsing_literals import unquote

FIT = "grid-self-alignment-fit-content-001.html"
POSITIONS = "grid-self-alignment-positional-values-001.html"
OFFSETS = {"grid-self-alignment-safe-overflow.html", "grid-self-alignment-unsafe-overflow-001.html"}
RECTS = """
    const gridRect = item.parentElement.getBoundingClientRect();
    const itemRect = item.getBoundingClientRect();
"""
START = "left:itemRect.left-gridRect.left,top:itemRect.top-gridRect.top"


def matches(path: Path) -> bool:
    return path.parent.name == "alignment" and path.name in {FIT, POSITIONS, *OFFSETS}


def _style(text):
    result = {}
    for part in text.split(";"):
        if not part.strip():
            continue
        key, sep, value = part.partition(":")
        key = key.strip()
        if not sep or key in result or not value.strip() or "!" in value:
            raise ValueError("unknown or repeated declaration")
        result[key] = value.strip()
    return result


class _Source(Fixture):
    ahem = False

    def handle_starttag(self, tag, attrs):
        data = dict(attrs)
        if len(data) != len(attrs) or any(not v or k.startswith("on") for k, v in attrs):
            raise ValueError("unsupported attribute")
        if tag == "div":
            if (data.keys() - {"id", "style", "class", "data-expected-left", "data-expected-top"}
                    or data.get("id") in self.ids):
                raise ValueError("unsupported alignment div")
        elif tag == "script":
            if data and data not in ({"src": "/resources/testharness.js"},
                                     {"src": "/resources/testharnessreport.js"}):
                raise ValueError("unexpected script source")
        elif tag == "link":
            if data == {"rel": "stylesheet", "href": "/fonts/ahem.css"}:
                self.ahem = True
            elif data.get("rel") not in ("help", "author"):
                raise ValueError("unknown stylesheet")
        elif tag != "meta" and (tag not in ("html", "head", "body", "style") or data):
            raise ValueError("unsupported alignment markup")
        if tag == "link" and data.get("href", "").startswith("/css/support/"):
            raise ValueError("external rules are not supported")
        super().handle_starttag(tag, attrs)
        if tag == "div":
            self.stack[-1].line = self.getpos()[0]

    def add_rules(self, source):
        css = re.sub(r"/\*.*?\*/", "", source, flags=re.S)
        rule = re.compile(r"\s*(\.[\w-]+)\s*\{([^{}]*)\}")
        while css.strip():
            m = rule.match(css)
            if not m or m[1] in self.rules:
                raise ValueError("expected simple class selectors")
            self.rules[m[1]] = _style(m[2])
            css = css[m.end():]

    def style(self, element):
        result = {}
        names = element.attrs.get("class", "").split()
        for selector, style in self.rules.items():
            if selector[1:] in names:
                result.update(style)
        result.update(_style(element.attrs.get("style", "")))
        return result

    def items(self):
        if len(self.stack) != 1:
            raise ValueError("unbalanced grids")
        for grid in self.stack[0].children:
            if grid.attrs == {"id": "log"} and not grid.children and not grid.text.strip():
                continue
            item, = grid.children
            root, style = self.style(grid), self.style(item)
            if (item.children or grid.text.strip() or root.get("display") != "grid" or
                    not re.fullmatch(r"\d+px(?: \d+px)* / \d+px(?: \d+px)*", root.get("grid-template", "")) or
                    root.keys() - {"display", "grid-template", "font"} or
                    style.keys() - {"width", "height", "background", "grid-area",
                                    "align-self", "justify-self"} or
                    "item" in grid.attrs.get("class", "").split() or
                    "item" not in item.attrs.get("class", "").split()):
                raise ValueError("unexpected alignment grid")
            child = dict(declarations=boxes.declarations(style, {"grid-area", "align-self", "justify-self"}))
            for key in ("width", "height"):
                if style.get(key, "auto") != "auto":
                    child[key] = boxes.px(style[key])
                    if child[key] < 0:
                        raise ValueError("negative preferred dimension")
            if item.text.strip():
                font = re.fullmatch(r"(\d+px)/1 Ahem", root.get("font", ""))
                if not self.ahem or not font or not re.fullmatch("[X ]+", item.text):
                    raise ValueError("unknown text metrics")
                child.update(boxes.text_run(item.text, {"font-family": "Ahem", "font-size": font[1],
                                                        "line-height": font[1]}))
            yield item, dict(declarations=boxes.declarations(root, {"display", "grid-template"}),
                             children=[child], context=boxes.root_box(root, {}))


def _check(line, field, value):
    if not re.fullmatch("-?[0-9]+", value):
        raise ValueError("non-integral assertion")
    key = {"left": "x", "top": "y", "width": "width", "height": "height"}[field]
    check = dict(line=line, index=1, key=key, mode="equals", value=int(value))
    if key in ("x", "y"):
        check["relative_to"] = 0
    return check


def _loop(script, items):
    script.expect('for(const item of document.querySelectorAll(".item")){test(()=>{' + RECTS)
    for field in ("left", "top"):
        script.expect(f"assert_equals(itemRect.{field}-gridRect.{field},"
                      f"Number(item.dataset.expected{field.title()}),")
        unquote(script.pop())
        script.expect(");")
    script.expect("""}, `${item.getAttribute("style")} places the item's margin box within its grid area`);}""")
    for item, layout in items:
        checks = [_check(item.line, field, item.attrs["data-expected-" + field]) for field in ("left", "top")]
        yield case(item.line, "geometry", checks=checks, **layout)


def _tests(script, items, fit):
    targets = {item.attrs["id"]: layout for item, layout in items}
    if fit:
        script.expect("setup({explicit_done:true});")
    helper = "itemMetrics" if fit else "startEdgeOffset"
    script.expect("function " + helper + "(id){const item=document.getElementById(id);" + RECTS)
    script.expect("return{" + ("width:itemRect.width,height:itemRect.height," if fit else "") + START)
    script.take(",")
    script.expect("};}")
    if fit:
        script.expect("document.fonts.ready.then(()=>{")
    while script.take("test"):
        line = script.lines[script.pos - 1]
        script.expect("(()=>{")
        bound = None
        if script.take("const"):
            script.expect("metrics=" + helper + "(")
            bound = unquote(script.pop())
            script.expect(");")
        checks, names = [], set()
        while script.take("assert_equals"):
            location = script.lines[script.pos - 1]
            script.expect("(")
            if bound is not None and script.take("metrics"):
                names.add(bound)
            else:
                script.expect(helper + "(")
                names.add(unquote(script.pop()))
                script.expect(")")
            script.expect(".")
            field = script.pop()
            if not fit and field not in ("left", "top"):
                raise ValueError("unknown offset field")
            script.expect(",")
            checks.append(_check(location, field, script.pop()))
            if script.take(","):
                unquote(script.pop())
            script.expect(");")
        script.expect("},")
        unquote(script.pop())
        script.expect(");")
        target, = names
        if bound is not None and bound != target:
            raise ValueError("mixed metrics targets")
        yield case(line, "geometry", checks=checks, **targets[target])
    if fit:
        script.expect("done();});")


def cases(path: Path) -> list[dict]:
    try:
        if not matches(path):
            raise ValueError("unexpected alignment fixture")
        source = _Source(path)
        (line, code), = source.scripts
        script = Statements(code, line)
        items = list(source.items())
        results = list(_loop(script, items) if path.name == POSITIONS
                       else _tests(script, items, path.name == FIT))
        if script.pos != len(script.tokens) or not results:
            raise ValueError("extra statements or missing assertions")
        return results
    except (ValueError, KeyError, TypeError, IndexError) as error:
        return [unsupported(1, f"unrecognized alignment fixture: {error}")]
