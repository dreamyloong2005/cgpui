"""Relative DOMRect checks using CGPUI text layout, not browser font metrics.

These WPT programs have no fixed pixel oracle. Keep the authored text,
style and assertions separate: native code emits only actual box heights.
"""
import math
import re

from . import boxes
from .definition_sources import Statements
from .fixtures import Fixture
from .harness_sources import declarations
from .parsing_cases import case
from .parsing_literals import unquote


def _inputs(path):
    doc = Fixture(path, path.parents[1])
    rule = re.compile(r"([.#][a-zA-Z-]+)\s*\{([^{}]+)\}")
    css, = doc.css
    if rule.sub("", css).strip() or doc.stack or doc.loose_text:
        raise ValueError("unexpected text probe document")
    rules = {}
    for match in rule.finditer(css):
        if match[1] in rules:
            raise ValueError("duplicate text probe rule")
        rules[match[1]] = declarations(match[2])
    code, = doc.scripts
    line = path.read_text(encoding="utf8").split(code, 1)[0].count("\n") + 1
    script = Statements(code, line)
    script.expect("test(()=>{")
    return doc.nodes, rules, script


def _finish(script):
    script.expect("},")
    unquote(script.pop())
    script.expect(");")
    if script.pos != len(script.tokens):
        raise ValueError("unexpected additional text assertion")


def _edges(key, value):
    return {key + "_" + side: boxes.px(value) for side in ("left", "right", "top", "bottom")}


def _text(node):
    text = " ".join(node["text"].split())
    if not text or not text.isascii() or not text.isprintable():
        raise ValueError("expected a nonempty text label")
    return text


def shrink(path):
    nodes, rules, script = _inputs(path)
    if ([n["parent"] for n in nodes] != [-1, 0, 1] or
            [n["attrs"] for n in nodes] != [{"id": k} for k in ("container", "grid", "item")] or
            any(n["tag"] != "div" for n in nodes) or
            any(n["text"].strip() for n in nodes[:2])):
        raise ValueError("expected a single text item and containing block")
    script.expect("""const heightBeforeShrinking = grid.getBoundingClientRect().height;
                  container.style.width = """)
    after = boxes.px(unquote(script.pop()))
    script.expect(";")
    line = script.lines[script.pos]
    script.expect("assert_greater_than(grid.getBoundingClientRect().height,heightBeforeShrinking);")
    _finish(script)
    outer, grid, item = (rules[k] for k in ("#container", "#grid", "#item"))
    if (grid.get("display") != "grid" or item.get("min-block-size") != "0" or
            outer.keys() != {"width"} or grid.keys() != {"display", "border"} or
            item.keys() != {"border", "min-block-size"}):
        raise ValueError("unsupported shrinking grid styles")
    before = boxes.px(outer["width"])
    if not before > after > 0:
        raise ValueError("container must shrink")
    context = dict(frame_width=before, new_width=after, **_edges("border", grid["border"].split()[0]))
    # Labels, unlike GridElement, do not add their paint-only border
    # to the measured size. Project these edges onto their content inset.
    child = dict(min_height=0, **_edges("padding", item["border"].split()[0]))
    return case(line, "relayout", boxes.template(grid), "native-text", context=context,
                underlying=_text(nodes[2]), children=[child], phases=2, measurement="grid height",
                relations=[["assert_greater_than", 1, 0]])


def siblings(path, *, lanes=False):
    nodes, rules, script = _inputs(path)
    display = "grid-lanes" if lanes else "grid"
    grid, card, content, footer = (rules[k] for k in ("." + display, ".card", ".content", ".footer"))
    fields = {"display", "width", "gap"}
    if lanes:
        fields.add("grid-template-rows")
    if (grid.keys() != fields or grid["display"] != display or
            footer != {"overflow": "hidden"} or
            any(s.get("display") != "grid" or s.get("grid-template-rows") != "subgrid"
                for s in (card, content))):
        raise ValueError("unsupported nested subgrid styles")
    if (len(nodes) != 13 or nodes[0]["attrs"] != {"class": display} or
            nodes[0]["text"].strip()):
        raise ValueError("expected three sibling subgrids")
    labels, children, ids = [], [], []
    for i in (1, 5, 9):
        frame, title, inner, leaf = nodes[i:i+4]
        if ([n["parent"] for n in nodes[i:i+4]] != [0, i, i, i+2] or
                [n["tag"] for n in nodes[i:i+4]] != ["div", "h2", "div", "div"] or
                frame["attrs"] != {"class": "card"} or inner["attrs"] != {"class": "content"}
                or leaf["attrs"].get("class") != "footer" or frame["text"].strip() or
                inner["text"].strip()):
            raise ValueError("expected a heading, nested subgrid and hidden-overflow footer")
        labels.extend((_text(title), _text(leaf)))
        ids.append(leaf["attrs"]["id"])
        item = dict(hidden=True, scrollable_x=True, scrollable_y=True, measure_leaf=True)
        nested = dict(template=boxes.template(content), declarations="grid-row:" + content["grid-row"],
                      children=[item], **_edges("padding", content["padding"]))
        children.append(dict(template=boxes.template(card), declarations="grid-row:" + card["grid-row"],
                             children=[dict(heading=True), nested],
                             **_edges("border", card["border"].split()[0])))
    for j, name in enumerate(ids, 1):
        script.expect(f'const h{j}=document.getElementById("{name}").getBoundingClientRect().height;')
    line = script.lines[script.pos]
    relations = []
    for j in (2, 3):
        script.expect(f"assert_equals(h{j},h1,")
        unquote(script.pop())
        script.expect(");")
        relations.append(["assert_equals", j-1, 0])
    _finish(script)
    context = dict(width=boxes.px(grid["width"]))
    if lanes:
        context.update(grid_profile=1, lane_rows=True)
    return case(line, "relayout", boxes.template(grid) + ";gap:" + grid["gap"], "native-text",
                context=context, children=children,
                underlying="\x1e".join(labels), phases=1, measurement="footer heights",
                relations=relations, targets=ids)


def compare_heights(row, value):
    heights = list(map(float, value.split()))
    if "new_width" in row["context"]:
        expected = [["assert_greater_than", 1, 0]]
    else:
        expected = [["assert_equals", 1, 0], ["assert_equals", 2, 0]]
    if (row["relations"] != expected or len(heights) != len(expected) + 1
            or not all(math.isfinite(h) and h > 0 for h in heights)):
        raise ValueError("invalid native text height sequence")
    differences = []
    for i, (op, left, right) in enumerate(row["relations"]):
        passed = heights[left] > heights[right] if op == "assert_greater_than" else heights[left] == heights[right]
        if not passed:
            differences.append(dict(ordinal=i, relation=op, actual=heights[left], reference=heights[right]))
    return dict(status="failed" if differences else "passed", actual=heights, differences=differences)
