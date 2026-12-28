"""Independent Box Alignment §4.2 fallback and Grid §11.6 export calculation."""
from hashlib import sha256
import re

NAME = "alignment/grid-container-baseline-001.html"
PIN = "71593e18615d385ba632ced3bee37a24385638d2700671b63dfa2292eaff4a9b"
MODE = "writing-mode:vertical-rl;text-orientation:sideways"


def _box(w, h, css=""):
    return dict(declarations=css, width=w, height=h)


def _layout(items, marker):
    width, height = max(w for w, _ in items), sum(h for _, h in items)
    mw, mh = marker
    # For vertical-rl sideways, the synthesized alphabetic baseline is
    # the left edge. The horizontal-tb LTR participant has no peer:
    # safe self-start is physical left, unlike the Grid's right start.
    baseline = 0
    rects = [0, 0, width, height+2*mh, baseline, 0, mw, mh, 0, mh, width, height]
    y = mh
    children = []
    for i, (w, h) in enumerate(items):
        css = "align-self:baseline;writing-mode:horizontal-tb" if i == 1 else ""
        children.append(_box(w, h, css))
        rects.extend([baseline if i == 1 else width-w, y, w, h])
        y += h
    # Grid 2 §11.6 exports the participant's baseline, even as the only
    # member of its group. Both surrounding empty markers align to it.
    rects.extend([baseline, y, mw, mh])
    grid = dict(declarations="", template="display:inline-grid;grid-auto-flow:column;" + MODE,
                children=children)
    return dict(kind="geometry", context={}, property="", expected=[], file=NAME,
                declarations=MODE+";display:grid;grid-auto-flow:column;align-items:baseline;inline-size:max-content",
                children=[_box(*marker), grid, _box(*marker)], actual=rects, used_edges=[0]*2*len(rects))


def _panels(source):
    if sha256(source).hexdigest() != PIN:
        return
    text = source.decode()
    items = [(int(w), int(h)) for w, h in re.findall(
        r"\.i[123] \{[^}]*?width: (\d+)px;\s*height: (\d+)px;", text)]
    lines = text.splitlines()
    for i, line in enumerate(lines):
        if ('class="wrapper"' not in line or "writing-mode: vertical-rl" not in line
                or 'class="i2" style="writing-mode: horizontal-tb;"' not in lines[i+4]):
            continue
        marker = re.search(r"width: (\d+)px; height: (\d+)px;", lines[i+1])
        row = _layout(items, tuple(map(int, marker.groups())))
        # Check that every assertion is exactly the competing position
        # obtained from container start instead of subject self-start.
        right = row["actual"][2] - items[1][0]
        checks, differences, messages = [], [], []
        for n, (index, delta) in enumerate(((1, 1), (4, 4), (6, 7))):
            attr = re.search(r'data-offset-x="(\d+)"', lines[i+delta])[1]
            if int(attr) != right or not right:
                return
            check = dict(index=index, key="x", value=right, attribute="data-offset-x", authored=attr,
                         line=i+delta+1, mode="offset", adjust=0)
            checks.append(check)
            differences.append(check | dict(ordinal=n, actual=0))
            messages.append([n, f'assert_equals: \n<div class="native" data-offset-x="{attr}"></div>\n'
                                f'offsetLeft expected {right} but got 0'])
        yield row | dict(line=i+1, status="failed", checks=checks, differences=differences,
                         check_layout=["failed"]*3, wpt_messages=messages)


def verify(grid, checks):
    candidates = [c for c in checks if c.get("file") == NAME and c.get("status") == "failed"]
    if not candidates:
        return {}
    try:
        panels = {p["line"]: p for p in _panels((grid/NAME).read_bytes())}
    except OSError:
        return {}
    results = {}
    for c in candidates:
        panel = panels.get(c.get("line"))
        if panel and type(c.get("id")) is int and panel | dict(id=c["id"]) == c:
            results[c["id"]] = dict(
                rule="first-baseline-safe-self-start", spec="https://www.w3.org/TR/css-align-3/#baseline-values",
                resolution="https://github.com/w3c/csswg-drafts/issues/13539",
                grid_spec="https://www.w3.org/TR/css-grid-2/#grid-baselines",
                subject_start_x=panel["actual"][16], container_start_x=panel["checks"][1]["value"],
                exported_x=panel["actual"][4], assertion_lines=[check["line"] for check in panel["checks"]])
    return results
