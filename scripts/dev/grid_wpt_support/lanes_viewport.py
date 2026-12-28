"""Pinned Grid Lanes viewport and direction programs, with native getter traces."""
from collections import defaultdict
from hashlib import sha256
import re

from . import boxes, wpt_replay
from .parsing_cases import case
from .parsing_fixtures import Fixture, dimensions

DIRECTION = "grid-lanes/track-sizing/dynamic-grid-track-direction.tentative.html"
OVERFLOW = "grid-lanes/overflow/grid-lanes-scrollable-overflow-001.html"
DIGESTS = {
    DIRECTION: "a33eff8bbbf4e0006acd36baa1da427e7760160b4d3e5233fb72975620940d31",
    OVERFLOW: "dc3431172016d5de324840b69c108a90e2e2b48f7613d49d302b7195beb23dec",
}


def _source(path, name):
    if sha256(path.read_bytes()).hexdigest() != DIGESTS.get(name):
        raise ValueError("untrusted lane viewport script")
    return Fixture(path)


def _box(fixture, child):
    style = fixture.style(child)
    box = dimensions(style)
    box["declarations"] = boxes.declarations(style, {"grid-column", "grid-row"})
    if "margin-bottom" in style:
        box["margin_bottom"] = boxes.px(style["margin-bottom"])
    if style.get("position") == "absolute":
        if style.get("inset") != "0" or box.keys() - {"declarations"}:
            raise ValueError("expected an auto-sized item with zero insets")
        box.update(absolute=True, zero_insets=True)
    return box


def cases(path, name):
    fixture = _source(path, name)
    [(line, code)] = fixture.scripts
    if name == DIRECTION:
        style = fixture.style(fixture.stack[0].children[0])
        [change] = re.findall(r"container.style.gridLanesDirection = '(\w+)'", code)
        before, after = re.findall(r"getPropertyValue\('[^']+'\),\s*\"([^\"]+)\"", code)
        return [case(line + code[:code.index("assert_equals")].count("\n"), "relayout",
                     boxes.declarations(style, boxes.GRID), "lane-viewport-direction", before + "\x1e" + after,
                     context={"grid_profile": 1}, phases=2, to="grid-lanes-direction:" + change,
                     viewport_target=".grid-lanes")]
    output = []
    for match in re.finditer(r'checkScrollableOverflow\("([^"]+)", (\d+), (\d+),|'
                             r'const outOfFlow = document.getElementById\("([^"]+)"\)', code):
        ident, x, y, absolute = match.groups()
        if absolute:
            x, y = re.findall(r'assert_equals\(outOfFlow\.offset(?:Top|Height), (\d+),', code)
        parent = fixture.parents[absolute] if absolute else fixture.ids[ident]
        style = fixture.style(parent)
        context = dimensions(style)
        for side in ("left", "right", "top", "bottom"):
            padding = style.get("padding-" + side, style["padding"])
            context["padding_" + side] = 0 if padding == "0" else boxes.px(padding)
        rows = "grid-template-rows" in style and "grid-template-columns" not in style
        context.update(grid_profile=1, lane_grid_y=rows != (style.get("writing-mode") == "vertical-rl"))
        prop = "lane-viewport-position" if absolute else "lane-viewport-scroll"
        output.append(case(line + code[:match.start()].count("\n"), "relayout",
                           boxes.declarations(style, boxes.GRID | {"gap"}), prop, f"{x} {y}",
                           context=context, children=[_box(fixture, e) for e in parent.children],
                           viewport_target=ident or absolute))
    if len(output) != 6:
        raise ValueError("incomplete scrolling probes")
    return output


def verify(grid, checks, browser):
    groups = defaultdict(list)
    for c in checks:
        if "viewport_target" in c:
            groups[c["file"]].append(c)
    programs, rows, active = [], [], []
    for name, group in groups.items():
        if not browser or any("actual" not in c for c in group):
            for c in group:
                if c["status"] == "passed":
                    c.update(status="unsupported", reason="needs native lane viewport trace and Chromium")
            continue
        [(_, code)] = _source(grid / name, name).scripts
        programs.append("(document, window, test) => {\n" + code + "\n}")
        rows.append([[c["viewport_target"], c["to"] if "to" in c else "", c["actual"]] for c in group])
        active.extend(group)
    if not active:
        return
    helpers = [wpt_replay._script(grid.parents[1] / "resources", "testharness.js"),
               "const programs = [" + ",\n".join(programs) + "];"]
    page = wpt_replay.document(helpers, rows, "lanes_viewport_host.js")
    failures = wpt_replay.verified_failures(len(active), wpt_replay.execute(page, browser))
    for i, check in enumerate(active):
        check["viewport_replay"] = "failed" if i in failures else "passed"
        if i in failures:
            check["viewport_message"] = failures[i]
        if check["viewport_replay"] != check["status"]:
            check.update(status="failed", error="native lane viewport comparison disagrees with WPT")
