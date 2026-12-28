"""Grid §11.4 tests the item's size dependence, not whether its baseline moves."""
from collections import Counter
from hashlib import sha256
import re

from . import protocol, wpt_replay

NAME = "alignment/grid-self-baseline-not-applied-if-sizing-cyclic-dependency-003.html"
PIN = {
    "css/css-grid/" + NAME: "aac78658f79d1d24e823a128d739812e7f818b3bc257cfff1c28fe4042784e73",
    "css/support/alignment.css": "cd8a1bdcdb75db1f51af69c466567c7109fae8cec96ef9760791bdc59295fc80",
    "css/support/grid.css": "b2f35862e7b8fa9dcae8f4f8d25add78d93f3e7993e08a4337030a4dd2d4425e",
    "fonts/ahem.css": "5d8b9526d7be573871022125d5ec44f4893e4d851c26ab3fb6df44219422111c",
    **{"resources/" + k: v for k, v in wpt_replay.SCRIPTS.items()},
}
FLEX = "minmax(0px, 1fr)"
FONTS = (30, 20, 80)
METRICS = ("data-offset-x", "data-offset-y", "data-expected-width", "data-expected-height")
TARGETS = (1, 2)


def _source(grid):
    if grid is None or grid.name != "css-grid" or grid.parent.name != "css":
        return None
    try:
        files = {}
        for path, digest in PIN.items():
            file = grid.parents[1] / path
            if file.is_symlink() or sha256(data := file.read_bytes()).hexdigest() != digest:
                return None
            files[path] = data
        return files["css/css-grid/" + NAME].decode().splitlines()
    except (OSError, UnicodeError):
        return None


def _query(panel):
    # Three rows and three transposed controls; item order is DOM order.
    row = panel < 3
    tracks = "auto 50px 100px"
    cols, rows, align = (tracks, FLEX, "align") if row else (FLEX, tracks, "justify")
    css = (f"display:inline-grid;grid-template-columns:{cols};grid-template-rows:{rows};"
           f"{align}-items:baseline;text-orientation:sideways")
    children = []
    for i, em in enumerate(FONTS):
        vertical = i in ((0,), (2,), (1,), (1, 2), (1, 2), (2,))[panel]
        children.append(dict(declarations=";writing-mode:vertical-lr" if vertical else "",
                             min_content=em, max_content=em, line_height=em, space_width=em, word_0=em,
                             vertical=vertical, vertical_rl=False, sideways=True))
    if panel in TARGETS:
        children[0]["height_percent"] = 50
    if panel >= 4:
        children[0].update(width_percent=50, height=50)
    return dict(kind="geometry", property="", declarations=css,
                context=dict(em=15, available_width=784), children=children)


def _layout(query, natural_exception=False):
    # Ahem É: natural alphabetic at 4/5 from top (1/5 from left in
    # vertical-lr sideways). Orthogonal subjects synthesize at bottom/left.
    css = query["declarations"]
    row = "align-items:" in css
    boxes = query["children"]
    percent_key = "height_percent" if row else "width_percent"
    # The first item is the only varying subject. The fixture's competing
    # rule exempts a natural baseline from the size-dependency test.
    cyclic = FLEX in css and percent_key in boxes[0]
    natural = boxes[0]["vertical"] != row
    participate = not boxes[0]["declarations"].startswith("align-self:") and (
        not cyclic or (natural_exception and natural))
    ascent = [em if b["vertical"] == row else 4*em//5 for em, b in zip(FONTS, boxes, strict=True)]
    anchors = ascent if row else [em-at for em, at in zip(FONTS, ascent, strict=True)]
    group = max(anchors[0 if participate else 1:])
    shims = [group-at if i or participate else 0 for i, at in enumerate(anchors)]
    # Grid §§12.5,12.7: one indefinite 1fr track takes the largest
    # shimmed max-content contribution. Its percentage is resolved later.
    fixed = re.search(r"grid-template-rows:(\d+)px;", css)
    track = int(fixed[1]) if fixed else max(em+shim for em, shim in zip(FONTS, shims, strict=True))
    across = (boxes[0].get("height", 30) if not row else 30, 50, 100)

    def rect(x, y, w, h):
        return [x, y, w, h] if row else [y, x, h, w]

    result = rect(0, 0, sum(across), track)
    for i, (em, width) in enumerate(zip(FONTS, across, strict=True)):
        percent = boxes[i].get(percent_key)
        size = track*percent//100 if percent else em
        result.extend(rect(sum(across[:i]), shims[i], width, size))
    return result


def _panel(lines, panel):
    line = 52 + 7*panel
    query = _query(panel)
    # Only the first box in a percentage panel must fall back. The two
    # row failures require exactly the alternative with that box shimmed.
    actual = _layout(query)
    authored = _layout(query, natural_exception=True)
    checks, outcomes, differences, messages = [], [], [], []
    for index in range(1, 4):
        attrs = re.findall(r'(data-[\w-]+)="(\d+)"', lines[line+index-1])
        if tuple(k for k, _ in attrs) != METRICS:
            return None
        for axis, (attribute, value) in enumerate(attrs):
            at = 4*index+axis
            if value != str(authored[at]):
                return None
            key = ("x", "y", "width", "height")[axis]
            check = dict(index=index, key=key, value=int(value), attribute=attribute, authored=value,
                         line=line+index, mode="offset", adjust=0)
            ordinal = len(checks)
            checks.append(check)
            matched = actual[at] == authored[at]
            outcomes.append("passed" if matched else "failed")
            if not matched:
                label = "offsetTop" if key == "y" else "height"
                differences.append(dict(check, ordinal=ordinal, actual=actual[at]))
                messages.append([ordinal, f'assert_equals: \n<div class="native" {attribute}="{value}"></div>\n'
                                          f'{label} expected {value} but got {actual[at]}'])
    return dict(query, file=NAME, line=line, expected=[], actual=actual, checks=checks,
                used_edges=[0]*32, differences=differences, check_layout=outcomes,
                status="failed" if differences else "passed", **({"wpt_messages": messages} if messages else {}))


def _controls(panel):
    # Change only one input. Restore participation either by removing the
    # percentage or by making the track independent of the item.
    for control in ("original", "explicit", "percentage", "natural", "fixed"):
        query = _query(panel)
        box = query["children"][0]
        if control == "explicit":
            box["declarations"] = "align-self:safe self-start"
        elif control == "percentage":
            box["height_percent"] = 75
        elif control == "natural":
            del box["height_percent"]
        elif control == "fixed":
            height = _layout(query, natural_exception=True)[3]
            query["declarations"] = query["declarations"].replace(FLEX, f"{height}px")
        geometry = _layout(query)
        yield query, list(map(str, [*geometry, ":", *([0]*32)]))


def _same(actual, expected):
    # Reject bool/int aliasing, stray errors, extra or missing replay fields.
    if type(expected) in (int, float):
        return type(actual) in (int, float) and actual == expected
    if type(actual) is not type(expected):
        return False
    if isinstance(expected, dict):
        return actual.keys() == expected.keys() and all(
            _same(actual[k], v) and (k not in ("line", "ordinal", "index", "id") or type(actual[k]) is int)
            for k, v in expected.items())
    if isinstance(expected, list):
        return len(actual) == len(expected) and all(map(_same, actual, expected))
    return actual == expected


def verify(grid, checks):
    cases = [c for c in checks if c.get("file") == NAME]
    if len(cases) != 6 or not any(c.get("status") == "failed" for c in cases):
        return {}
    lines = _source(grid)
    if not lines or len(lines) < 90 or any(type(c.get("id")) is not int or c["id"] < 0 for c in checks):
        return {}
    counts = Counter(c["id"] for c in checks)
    for panel, case in enumerate(cases):
        model = _panel(lines, panel)
        if not model or counts[case["id"]] != 1 or not _same(case, dict(model, id=case["id"])):
            return {}
    probes = [q for panel in TARGETS for q in _controls(panel)]
    answers = protocol.run([q for q, _ in probes])
    if len(answers) != len(probes):
        return {}
    for (status, raw), (_, expected) in zip(answers, probes, strict=True):
        if status != "ok" or raw.replace(":", " : ").split() != expected:
            return {}
    evidence = {}
    for panel in TARGETS:
        case = cases[panel]
        alternative = _layout(_query(panel), natural_exception=True)
        evidence[case["id"]] = dict(
            rule="cyclic-first-baseline-size", spec="https://www.w3.org/TR/css-grid-2/#column-align",
            shims="https://www.w3.org/TR/css-grid-2/#algo-baseline-shims",
            dependency="https://github.com/w3c/csswg-drafts/issues/1365",
            resolution="https://github.com/w3c/csswg-drafts/issues/3042",
            persistence="https://github.com/w3c/csswg-drafts/issues/3046",
            history="https://github.com/web-platform-tests/wpt/commit/98d27186b2970268b79e7c8af902b59a40e40d06",
            track=FLEX, height_percent=50, natural_baseline=24, fallback="safe self-start",
            row_height=case["actual"][3], subject_y=case["actual"][5], subject_height=case["actual"][7],
            participating_height=alternative[3], participating_y=alternative[5],
            participating_subject_height=alternative[7], controls=[c["id"] for c in cases if c["status"] == "passed"],
            native_probes={"fallback": ["original", "safe self-start", "75%"],
                           "participating": ["auto", "fixed row"]})
    return evidence
