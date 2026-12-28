"""Grid §12.5 shims and Align §9.3 safe positioning are separate operations.

Replay both writing modes, including the successful panels. Only classify
an exact unsafe right alignment of the overflowing group, never a width or
baseline error. Original check-layout assertions and verdicts stay intact.
"""
from hashlib import sha256

from . import protocol, wpt_replay

PAIR = {flow: f"layout-algorithm/grid-minimum-contribution-baseline-shim-vertical-{flow}.html"
        for flow in ("lr", "rl")}
PIN = {
    "css/css-grid/"+PAIR["lr"]: "4ba56d319404f5fe3ed885578f5391bcb8839f30316c259f58c4dbcde5751f4c",
    "css/css-grid/"+PAIR["rl"]: "3551d903132ee95dda0ba65ebb015d63ee598008526d4fc35da6e9dd94391f66",
    **{"resources/"+k: v for k, v in wpt_replay.SCRIPTS.items()},
}
MAXIMA = (0, 75, 88, 100, 150, None)
ALIGN = "https://www.w3.org/TR/css-align-3/#"


def _sources(grid):
    if grid is None or grid.name != "css-grid" or grid.parent.name != "css":
        return {}
    files = {}
    try:
        for key, digest in PIN.items():
            path = grid.parents[1] / key
            if path.is_symlink() or sha256(data := path.read_bytes()).hexdigest() != digest:
                return {}
            if key.endswith(".html"):
                files[key] = data.decode().splitlines()
    except (OSError, UnicodeError):
        return {}
    return {flow: files["css/css-grid/"+name] for flow, name in PAIR.items()}


def _track(cap):
    return "minmax(auto, " + ("auto" if cap is None else f"{cap}px") + ")"


def _query(flow, cap, direction=None, first=25):
    # Each zero-font strut holds a 25px inline block. Its top/bottom
    # alignment puts the vertical line's physical baseline at x=25/0.
    child = dict(declarations=";writing-mode:vertical-"+flow, min_content=25, max_content=25, line_height=25)
    area = "grid-column-start:1;grid-column-end:2;grid-row-start:1;grid-row-end:3"
    children = [dict(child, padding_left=25, baseline_x=first), dict(child, padding_right=25, baseline_x=0),
                dict(declarations=area, absolute=True, left=0, right=0, top=0, bottom=0)]
    column = f"{cap}px" if direction else _track(cap)
    css = f"display:grid;grid-template-columns:{column};grid-template-rows:50px 50px;justify-items:baseline"
    if direction:
        css += ";direction:"+direction
    return dict(kind="geometry", property="", declarations=css, children=children,
                context=dict(width=cap if direction else 0, height=0, em=0))


def _model(flow, cap, direction=None, first=25):
    query = _query(flow, cap, direction, first)
    items = query["children"][:2]
    pads = [b.get("padding_left", 0)+b.get("padding_right", 0) for b in items]
    widths = [pad+b["min_content"] for pad, b in zip(pads, items, strict=True)]
    lines = [b.get("padding_left", 0)+b["baseline_x"] for b in items]
    distances = [w-x if flow == "rl" else x for w, x in zip(widths, lines, strict=True)]
    shims = [max(distances)-x for x in distances]
    # Grid §§6.6,12.5: fixed max caps the automatic minimum but cannot
    # eat into padding plus shim. Root width zero leaves no room to grow.
    floor = max(p+s for p, s in zip(pads, shims, strict=True))
    group = max(w+s for w, s in zip(widths, shims, strict=True))
    track = cap if direction else max(floor, min(group, cap if cap is not None else group))
    # Align §§4.1–4.4,6.4,9.3: a right-facing self-start stays right
    # only when the group fits or the Grid's own start side is right.
    right = flow == "rl"
    safe_right = right if track >= group else direction == "rtl"
    offsets = [max(lines)-x for x in lines]
    safe = [(track-group if safe_right else 0)+x for x in offsets]
    unsafe = [(track-group if right else 0)+x for x in offsets]
    boxes = [0, 0, query["context"]["width"], 0, safe[0], 0, widths[0], 50,
             safe[1], 50, widths[1], 50, 0, 0, track, 100]
    edges = [0]*32
    edges[15], edges[21] = pads
    return query, boxes, edges, dict(track_width=track, group_width=group, shims=shims,
                                    baseline_x=lines, outer_floor=floor, safe_x=safe, unsafe_x=unsafe)


def _panel(lines, flow, index):
    line = 58+6*index
    cap = MAXIMA[index]
    if len(lines) < line+3 or lines[line-1] != f'<div class="grid" style="grid-template-columns: {_track(cap)};">':
        return None
    query, actual, edges, model = _model(flow, cap)
    checks, differences, outcomes, messages = [], [], [], []
    for child, name in enumerate(("item1", "item2", "area"), 1):
        tags = []
        keys = ("width", "height") if child == 3 else ("x", "y")
        for axis, key in enumerate(keys):
            attribute = ("data-expected-" if child == 3 else "data-offset-")+key
            got = actual[4*child + axis + (2 if child == 3 else 0)]
            value = model["unsafe_x"][child-1] if key == "x" else got
            tags.append(f'{attribute}="{value}"')
            check = dict(index=child, key=key, value=value, attribute=attribute, authored=str(value),
                         line=line+child, mode="offset", adjust=0)
            ordinal = len(checks)
            checks.append(check)
            outcomes.append("passed" if got == value else "failed")
            if got != value:
                differences.append(dict(check, ordinal=ordinal, actual=got))
                messages.append([ordinal, f'assert_equals: \n<div class="native" {tags[-1]}></div>\n'
                                          f'offsetLeft expected {value} but got {got}'])
        if lines[line+child-1].strip() != f'<div class="{name}" {" ".join(tags)}></div>':
            return None
    return dict(query, file=PAIR[flow], line=line, expected=[], actual=actual, used_edges=edges,
                checks=checks, differences=differences, check_layout=outcomes,
                status="failed" if differences else "passed", **({"wpt_messages": messages} if messages else {}))


def _exact(actual, expected):
    if type(expected) in (int, float):
        return type(actual) in (int, float) and actual == expected
    if type(actual) is not type(expected):
        return False
    if isinstance(expected, dict):
        return actual.keys() == expected.keys() and all(
            _exact(actual[k], v) and (k not in ("line", "ordinal", "index", "id") or type(actual[k]) is int)
            for k, v in expected.items())
    if isinstance(expected, list):
        return len(actual) == len(expected) and all(map(_exact, actual, expected))
    return actual == expected


def _confirmed(probes):
    answers = protocol.run([p[0] for p in probes])
    if not isinstance(answers, list) or len(answers) != len(probes):
        return False
    for answer, (_, boxes, edges, _) in zip(answers, probes, strict=True):
        if not isinstance(answer, tuple) or len(answer) != 2:
            return False
        status, raw = answer
        if status != "ok" or not isinstance(raw, str):
            return False
        if raw.replace(":", " : ").split() != list(map(str, [*boxes, ":", *edges])):
            return False
    return True


def verify(grid, checks):
    if any(not isinstance(c, dict) or type(c.get("id")) is not int or c["id"] < 0 for c in checks):
        return {}
    cases = [c for c in checks if c.get("file") in PAIR.values()]
    if len(cases) != 12 or len({c["id"] for c in checks}) != len(checks):
        return {}
    sources = _sources(grid)
    if not sources:
        return {}
    probes, evidence = [], {}
    for flow in PAIR:
        for i, cap in enumerate(MAXIMA):
            row = cases[len(probes)]
            original = _panel(sources[flow], flow, i)
            if not original or not _exact(row, dict(original, id=cases[0]["id"]+len(probes))):
                return {}
            probes.append(_model(flow, cap))
            if original["status"] == "failed":
                evidence[row["id"]] = dict(
                    probes[-1][3], rule="baseline-group-safe-overflow", spec=ALIGN+"align-by-baseline",
                    fallback=ALIGN+"baseline-values", safety=ALIGN+"overflow-values",
                    start=ALIGN+"valdef-self-position-flex-start", margins=ALIGN+"baseline-self-alignment",
                    sizing="https://www.w3.org/TR/css-grid-2/#algo-baseline-shims",
                    source_sha256=PIN["css/css-grid/"+PAIR[flow]], column=_track(cap),
                    mirrored_control=cases[i]["id"], matching_width_control=cases[9]["id"])
    controls = []
    for flow in PAIR:
        for direction in ("ltr", "rtl"):
            for width, first in ((88, 25), (120, 25), (88, 5)):
                probes.append(_model(flow, width, direction, first))
                model = probes[-1][3]
                controls.append(dict(writing_mode="vertical-"+flow, direction=direction, track=width,
                                     group=model["group_width"], x=model["safe_x"]))
    if not _confirmed(probes):
        return {}
    return {i: dict(record, native_controls=controls) for i, record in evidence.items()}
