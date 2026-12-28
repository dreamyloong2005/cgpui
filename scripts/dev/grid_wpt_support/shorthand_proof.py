"""Grid 2 §7.2.6 + CSSOM: a shorthand serializes the resolved longhands.

The pinned test asks for the specified string even after generating a box.
Reconstruct its Ahem fixture independently, then check the actual geometry,
computed values and both resolved shorthands. Never change a WPT result.
"""
from hashlib import sha256

from . import protocol

NAME = "grid-layout-properties.html"
PIN = "d435fdf26a396edd94d9b414edd22f2bff5ffb410d5684dbe387b1dcf24de305"
AUTHORED = {
    117: "[a] auto [b] auto [c] / [d] auto [e] auto [f]",
    118: '"a b" "a b" / 50px 50px',
    119: '"a b" 100px / 50px',
}
EM = 50
WIDTH = 800


def _child(text):
    words = [len(word)*EM for word in text.split()]
    return dict(min_content=max(words), max_content=len(text)*EM, line_height=EM, space_width=EM,
                vertical=False, vertical_rl=False, sideways=False,
                **{f"word_{i}": w for i, w in enumerate(words)})


def _tracks(sizes, names):
    tokens = [f"{v}px" for v in sizes]
    if names:
        for i, name in enumerate(names):
            tokens.insert(2*i, f"[{name}]")
    return " ".join(tokens)


def _model(authored, children):
    # Only these three two-column row-auto-flow templates. The last has
    # one column size but two area cells, so its second column is auto.
    row_text, col_text = authored.split(" / ")
    areas = ['"a b"'] * row_text.count('"a b"')
    fixed = [int(v[:-2]) for v in col_text.split() if v.endswith("px")]
    # start alignment and ample available width: no stretching, all auto
    # columns grow to max-content. Only "I T" can wrap, once at its space.
    cols = [fixed[i] if i < len(fixed) else max(c["max_content"] for c in children[i::2])
            for i in range(2)]
    heights = [EM * (2 if "word_1" in c and c["max_content"] > cols[i % 2] else 1)
               for i, c in enumerate(children)]
    rows = [max(heights[i:i+2]) for i in range(0, len(children), 2)]
    if row_text.endswith("100px"):
        rows[0] = 100
    boxes = [0, 0, WIDTH, sum(rows)]
    for i in range(len(children)):
        r, c = divmod(i, 2)
        boxes.extend([sum(cols[:c]), sum(rows[:r]), cols[c], rows[r]])
    row_css = _tracks(rows, "" if areas else "abc")
    col_css = _tracks(cols, "" if areas else "def")
    if not areas:
        value = row_css + " / " + col_css
    elif len(areas) != len(rows):
        # Grid §7.4 has exactly one string per row. Adding an area string
        # for an implicit row would change the areas longhand (CSSOM).
        value = ""
    else:
        value = " ".join(f"{a} {h}px" for a, h in zip(areas, rows, strict=True)) + " / " + col_css
    return dict(rows=row_css, columns=col_css, areas=" ".join(areas) or "none", native_value=value, boxes=boxes)


def _controls(query, model, authored):
    # Geometry includes eight zero edge values for the root and each child.
    edges = [0] * (8*(1+len(query["children"])))
    yield dict(query, kind="geometry", property=""), [*model["boxes"], ":", *edges]
    yield dict(query, kind="computed", property="grid-template-areas"), model["areas"]
    yield dict(query, kind="computed", property="grid-template"), authored
    for axis in ("rows", "columns"):
        yield dict(query, kind="resolved", property="grid-template-"+axis), model[axis]
    for prop in ("grid-template", "grid"):
        yield dict(query, kind="resolved", property=prop), model["native_value"]


def _confirmed(controls):
    results = protocol.run([q for q, _ in controls])
    if len(results) != len(controls):
        return False
    for (status, raw), (_, expected) in zip(results, controls, strict=True):
        if status != "ok" or not isinstance(raw, str):
            return False
        if isinstance(expected, list):
            if raw.replace(":", " : ").split() != list(map(str, expected)):
                return False
        elif raw != expected:  # Includes a *successful* empty string.
            return False
    return True


def _exact(a, b):
    if isinstance(b, dict):
        return isinstance(a, dict) and a.keys() == b.keys() and all(_exact(a[k], v) for k, v in b.items())
    if isinstance(b, list):
        return isinstance(a, list) and len(a) == len(b) and all(map(_exact, a, b))
    return isinstance(a, bool) == isinstance(b, bool) and a == b


def verify(grid, checks):
    selected = []
    for i, row in enumerate(checks):
        if not isinstance(row, dict) or type(row.get("id")) is not int or row["id"] != i:
            return {}
        if row.get("file") == NAME and row.get("line") in tuple(AUTHORED):
            if type(row["line"]) is not int:
                return {}
            selected.append(row)
    if grid is None or len(selected) != 3*len(AUTHORED):
        return {}
    try:
        path = grid / NAME
        if path.is_symlink() or sha256(path.read_bytes()).hexdigest() != PIN:
            return {}
    except OSError:
        return {}
    start = selected[0]["id"]
    children = [_child(text) for text in ("I T", "IT", "I")]
    context = dict(width=WIDTH, em=EM, ch=EM)
    expected, controls, evidence = [], [], {}
    for line, authored in AUTHORED.items():
        i = start + len(expected)
        decl = "display:grid;grid-template:" + authored
        common = dict(file=NAME, line=line, property="grid-template")
        query = dict(declarations="justify-content:start;align-content:start;" + decl,
                     context=context, children=children)
        model = _model(authored, children)
        expected.extend([
            dict(common, id=i, kind="property", declarations="", expected=["present"], status="passed", actual="present"),
            dict(common, id=i+1, kind="specified", declarations=decl, context=context,
                 expected=[authored], status="passed", actual=authored),
            dict(common, id=i+2, kind="resolved", **query,
                 expected=[authored], status="failed", actual=model["native_value"]),
        ])
        controls.extend(_controls(query, model, authored))
        proof = dict(model, rule="resolved-shorthand-longhands", authored=authored, specified_control=i+1,
                     source_sha256=PIN, spec="https://www.w3.org/TR/css-grid-2/#resolved-track-list-standalone",
                     grammar="https://www.w3.org/TR/css-grid-2/#explicit-grid-shorthand",
                     full_grid="https://www.w3.org/TR/css-grid-2/#grid-shorthand",
                     cssom="https://www.w3.org/TR/cssom-1/#dom-window-getcomputedstyle",
                     read="https://www.w3.org/TR/cssom-1/#dom-cssstyledeclaration-getpropertyvalue",
                     serialize="https://www.w3.org/TR/cssom-1/#serialize-a-css-value",
                     resolution="https://github.com/w3c/csswg-drafts/issues/11382#issuecomment-2880835201")
        if model["native_value"] == "":
            # Drop only the third child: no implicit row, now representable.
            two = _model(authored, children[:2])
            if not two["native_value"]:
                return {}
            controls.extend(_controls(dict(query, children=children[:2]), two, authored))
            proof["two_item_control"] = two["native_value"]
        evidence[i+2] = proof
    return evidence if _exact(selected, expected) and _confirmed(controls) else {}
