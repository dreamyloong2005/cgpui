"""Replay pinned scrollbar scripts over one mutable, native nested-lanes tree.

Only the authored width and style writes enter the request. The scrollbar
expectations and all arithmetic stay in the original testharness script.
"""
from hashlib import sha256
import json
import math
import re

from . import boxes, wpt_replay
from .parsing_cases import case
from .parsing_fixtures import Fixture

PREFIX = "grid-lanes/subgrid/grid-lanes-subgridded-to-grid-lanes/track-sizing/row-subgrid-with-scrollbar-"
DIGESTS = {
    PREFIX + "002.html": "354f54ec955b8128cb67dbe087021200c9c5f3c090720306fed37a4c04ab652b",
    PREFIX + "003.html": "b8f7a781deee3847adaf0244d5d7d28271fb8dbc21e91eece0eb2eda75383559",
}
NODES = ["root", "subgrid outer", "subgrid middle", "subgrid inner", "leaf", "marker", "overflow"]


def _script(path, name):
    raw = path.read_bytes()
    if sha256(raw).hexdigest() != DIGESTS.get(name):
        raise ValueError("unreviewed nested scrollbar program")
    source = raw.decode("utf8")
    match, = re.finditer(r"<script>(.*?)</script>", source, re.S)
    return 1 + source.count("\n", 0, match.start()), match[1]


def _writes(code):
    prefix, *blocks = code.split("test(() => {")
    if prefix.strip() or not blocks:
        raise ValueError("expected synchronous scrollbar tests")
    writes = []
    for block in blocks:
        if 'document.querySelectorAll(".root, .subgrid")' in block:
            if re.findall(r'element\.style\.(\w+) = "(\w+)";', block) != [
                    ("border", "0"), ("padding", "0"), ("rowGap", "normal")]:
                raise ValueError("unsupported subgrid style reset")
            writes.append("reset")
        data, = re.findall(r"for \(const \[width, scrollbar\] of (\[.*?\])\) \{", block)
        if block.count("overflow.style.width = `${width}px`;") != 1:
            raise ValueError("missing width assignment")
        for width, _ in json.loads(data):
            if type(width) is not int or width < 0:
                raise ValueError("unsupported width mutation")
            writes.append("width:" + str(width))
    return writes


def _node(fixture, node, remaining):
    name = node.attrs["class"]
    if (not remaining or remaining.pop(0) != name or node.text.strip()
            or node.attrs.keys() - {"id", "class"}):
        raise ValueError("unexpected nested lane item")
    style = fixture.style(node)
    box = dict(declarations=boxes.declarations(style, {"grid-row", "aspect-ratio"}))
    if node.children:
        if (style["display"] != "grid-lanes" or len(node.children) != (3 if name == "subgrid inner" else 1)
                or style.keys() - {"border", "padding", "background", "display", "grid-template-rows",
                                   "grid-row", "row-gap", "width", "overflow"}):
            raise ValueError("unsupported nested lanes container")
        if "border" in style:
            width, solid, _ = style["border"].split()
            if solid != "solid":
                raise ValueError("unsupported border")
            box.update({"border_" + s: boxes.px(width) for s in ("left", "right", "top", "bottom")})
        if "padding" in style:
            box.update({"padding_" + s: boxes.px(style["padding"]) for s in ("left", "right", "top", "bottom")})
        if name == "subgrid middle":
            if style.get("overflow") != "auto":
                raise ValueError("expected an auto scroller")
            box.update(scrollable_x=True, scrollable_y=True)
        box["template"] = boxes.template(style)
        box["children"] = [_node(fixture, child, remaining) for child in node.children]
    elif style.keys() - {"width", "height", "background", "grid-row", "aspect-ratio", "min-width", "min-height"}:
        raise ValueError("unsupported lane leaf")
    for k in ("width", "height", "min-width", "min-height"):
        if k in style:
            box[k.replace("-", "_")] = 0 if style[k] == "0" else boxes.px(style[k])
    return box


def cases(path, name):
    line, code = _script(path, name)
    fixture = Fixture(path)
    body, = fixture.stack
    root, = body.children
    remaining = NODES.copy()
    box = _node(fixture, root, remaining)
    if remaining:
        raise ValueError("missing nested lane item")
    children, template = box.pop("children"), box.pop("template")
    bar = boxes.px(fixture.rules["::-webkit-scrollbar"]["height"])
    box.update(grid_profile=1, scrollbar_height=bar)
    writes = _writes(code)
    return [case(line, "relayout", template, "lane-scroll", context=box, children=children,
                 to="\x1e".join(writes), phases=len(writes) - writes.count("reset"))]


def trace(row, value):
    """Validate the entire transport; only the JS oracle can turn not-run into passed."""
    data = list(map(float, value.split()))
    if (not row["phases"] or len(data) != 9 * row["phases"] or
            not all(math.isfinite(x) and x >= 0 for x in data)):
        return dict(status="failed", error="incomplete native scrollbar trace")
    frames = [data[i:i+9] for i in range(0, len(data), 9)]
    observed = []
    for reset, width, rect, offset, client, h, w, scroll_width, client_width in frames:
        if (reset not in (0, 1) or not width.is_integer() or not offset.is_integer() or
                not client.is_integer() or client > offset or scroll_width < client_width):
            return dict(status="failed", error="invalid native scrollbar measurements")
        if reset:
            observed.append("reset")
        observed.append("width:" + str(int(width)))
    if observed != row["to"].split("\x1e"):
        return dict(status="failed", error="stale or reordered scrollbar mutations")
    return dict(status="not-run", actual=frames)


def verify(grid, checks, browser):
    programs, rows, active = [], [], []
    for c in checks:
        if c.get("property") != "lane-scroll" or c["status"] == "failed":
            continue
        if not browser or "actual" not in c:
            c.update(status="unsupported", reason="needs native scrollbar trace and Chromium")
            continue
        _, code = _script(grid / c["file"], c["file"])
        programs.append("(document, test, assert_equals) => {\n" + code + "\n}")
        rows.append(c["actual"])
        active.append(c)
    if not active:
        return
    helpers = [wpt_replay._script(grid.parents[1] / "resources", "testharness.js"),
               "const programs = [" + ",\n".join(programs) + "];"]
    page = wpt_replay.document(helpers, rows, "lanes_scroll_host.js")
    failures = wpt_replay.verified_failures(sum(4 * c["phases"] for c in active), wpt_replay.execute(page, browser))
    start = 0
    for c in active:
        end = start + 4 * c["phases"]
        misses = [[i - start, failures[i]] for i in range(start, end) if i in failures]
        c.update(status="failed" if misses else "passed", scrollbar_assertions=end - start)
        if misses:
            c.update(scrollbar_failures=misses, error=misses[0][1])
        start = end
