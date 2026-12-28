"""Safe static baseline fallback when a placed child exceeds even its original CB.

Only non-replaced children whose static rectangle already equals the IMCB.
Compare both authored baseline panels, two WPT edge controls and fresh native
safe self-* probes, including a fitting child where the fallback edges diverge.
"""
from collections import Counter
from hashlib import sha256

from . import pixels, protocol

PREFIX = "abspos/grid-abspos-staticpos-"
# First/last source lines; SHA-256 of first, ref, last, ref separated by NUL.
PIN = {
    "align-self-001": (80, 54, "b7af26951a32900e77d7dacdc8d80cfa92929ddbe9a204d45824a5925a454701"),
    "align-self-rtl-001": (82, 54, "ff504e140c0ed60efd6a1298442c027bc25a16b901022d6b395344fe22a8702c"),
    "align-self-rtl-002": (83, 55, "0278e9898bf867b05e8cc7c24df3e5db4ac64e80b2ea23fae153e2828ab5fce5"),
    "align-self-vertWM-001": (83, 55, "421e055003a5d766536c6d07d4ecd1c74c09c765a87336e6f45eed85111e9be1"),
    "align-self-vertWM-002": (84, 56, "0814fc579f488a18c103b3d64554164555fe0789fd22433b1ea4321abe3ba641"),
    "justify-self-001": (83, 55, "b7729350e1b8ffaeb7183d67e9d4843cf2494cdb76111e6cbed0065b8fea64a3"),
    "justify-self-rtl-001": (83, 55, "26a1a1f5075ab92c7289e63681cd7ca36f7a548e2c4ec21feb0948dfaf852b25"),
    "justify-self-rtl-002": (84, 56, "d14f18705d8944377053f2f6e285aa234253450ecd9eb412f87d19365b6ecd78"),
    "justify-self-vertWM-001": (82, 54, "df94ff0d3ee98fa53a8821fa4dd1d0e7f6bb04c4f186ab08600942ddb2178cc0"),
    "justify-self-vertWM-002": (83, 55, "4c4d5230c1892e90d67cd9a24598e714f88a7746ca505271bf6eea6dd41a1380"),
}


def _files(key):
    family, variant = key.rsplit("-", 1)
    return [PREFIX+family+part+"-"+variant+suffix for part in ("", "-last-baseline")
            for suffix in (".html", "-ref.html")]


def _pinned(grid, key):
    try:
        data = b"\0".join((grid/name).read_bytes() for name in _files(key))
    except OSError:
        return False
    return sha256(data).hexdigest() == PIN[key][2]


def run_controls(pairs):
    """Require exact native command streams, before any image expansion."""
    if not pairs:
        return False
    results = protocol.run([query for query, _ in pairs])
    if len(results) != len(pairs):
        return False
    for (status, raw), (_, expected) in zip(results, pairs, strict=True):
        if status != "ok" or not expected or raw.split() != [str(v) for rect in expected for v in rect]:
            return False
    return True


def model(key):
    inline, vertical, rtl = key.startswith("justify"), "vertWM" in key, "rtl" in key
    horizontal = inline != vertical
    reversed_axis = horizontal and (vertical or rtl)
    override = key.endswith("002")
    prop = "justify-self" if inline else "align-self"
    parent = "justify-items:center" if inline else "align-items:center"
    child = ""
    if vertical or rtl:
        parent = "writing-mode:vertical-rl" if vertical else "direction:rtl"
        if override:
            child = ";writing-mode:horizontal-tb" if vertical else ";direction:ltr"
    main, cross = "0px 2px 0px", "3px 2px 3px"
    cols, rows = (main, cross) if inline else (cross, main)
    css = f"display:grid;grid-template-columns:{cols};grid-template-rows:{rows};{parent}"
    area = "grid-column-start:2;grid-column-end:3;grid-row-start:2;grid-row-end:3;"
    px, py = (1, 2) if horizontal else (2, 1)
    context = dict(width=2*px, height=2*py, padding_left=px, padding_right=px, padding_top=py, padding_bottom=py,
                   shift_x=64, shift_y=64, stack_level_zero=True, border_left=1, border_right=1,
                   border_top=1, border_bottom=1, stroke_r=0, stroke_g=0, stroke_b=0, fill_r=255, fill_g=255, fill_b=0)
    w, h = 4*px+2, 4*py+2
    layers = [[64, 64, w, h, 255, 255, 0], [64, 64, w, 1, 0, 0, 0],
              [63+w, 65, 1, h-2, 0, 0, 0], [64, 63+h, w, 1, 0, 0, 0],
              [64, 65, 1, h-2, 0, 0, 0]]

    def probe(value, size, at):
        width, height = (size, 8) if horizontal else (8, size)
        item = dict(declarations=f"{area}{prop}:{value}{child}", width=width, height=height,
                    absolute=True, fill_r=0, fill_g=128, fill_b=128)
        query = dict(kind="reftest", property="", declarations=css, context=context, children=[item])
        # Cross-axis grid start: origin 67 plus 3px, or 67+4-3-8 from the right.
        x, y = (at, 70) if horizontal else (60 if vertical or rtl else 70, at)
        return query, layers + [[x, y, width, height, 0, 128, 128]]

    first_line, last_line, _ = PIN[key]
    tile = 14 if key == "align-self-001" else 16
    first, ref, last, last_ref = _files(key)
    # Grid §10.1 resolves lines 2/3 to [66,68]. Both auto insets therefore
    # resolve to zero. Position §2.1.1 uses the pre-placement padding box
    # [65,69] as original CB. Their union cannot fit 6px: align to its start.
    safe = 69-6 if reversed_axis else 65
    # Independent block reference: margins -4px and 0px from content edge.
    start, end = (62, 66) if reversed_axis else (66, 62)
    panels, probes = [], []
    for is_last, target in enumerate((start, end)):
        edge = "end" if is_last else "start"
        baseline = "last baseline" if is_last else "baseline"
        peer, expected = probe(edge, 6, target)
        query, actual = probe(baseline, 6, safe)
        panels.append(dict(peer, line=first_line+4+is_last, file=first, reference=ref,
                           float_tile=tile+2+is_last, expected=[], comparison_scale=1,
                           actual=expected, expected_rectangles=expected, **pixels.compare(expected, expected)))
        panels.append(dict(query, line=last_line if is_last else first_line, file=last if is_last else first,
                           reference=last_ref if is_last else ref, float_tile=1 if is_last else tile,
                           expected=[], comparison_scale=1, actual=actual, expected_rectangles=expected,
                           **pixels.compare(actual, expected)))
        # A 1px subject fits the track. Its own direction now distinguishes
        # self-start and self-end even when the parent uses the opposite flow.
        fit = 67 if bool(is_last) != (reversed_axis and not override) else 66
        for value in ("safe self-"+edge, baseline):
            probes.extend((probe(value, 6, safe), probe(value, 1, fit)))
    return panels, probes


def exact(a, b):
    """Coordinates may be integral floats, but booleans must remain flags."""
    if isinstance(b, dict):
        return isinstance(a, dict) and a.keys() == b.keys() and all(exact(a[k], v) for k, v in b.items())
    if isinstance(b, list):
        return isinstance(a, list) and len(a) == len(b) and all(map(exact, a, b))
    return isinstance(a, bool) == isinstance(b, bool) and a == b


def verify(grid, checks):
    if any(type(c.get("id")) is not int or type(c.get("file")) is not str for c in checks):
        return {}
    names = {c["file"] for c in checks if c.get("status") == "failed"}
    ids = Counter(c["id"] for c in checks)
    results, controls = {}, []
    for key in PIN:
        first, _, last, _ = _files(key)
        if not {first, last} <= names or not _pinned(grid, key):
            continue
        rows = [c for c in checks if c["file"] in (first, last)]
        if any(type(c.get(k)) is not int for c in rows for k in ("line", "float_tile")):
            continue
        lines = {(c["file"], c["line"]): c for c in rows}
        if len(lines) != len(rows) or len({(c["file"], c["float_tile"]) for c in rows}) != len(rows):
            continue
        panels, probes = model(key)
        matches = [lines.get((p["file"], p["line"])) for p in panels]
        if not all(c and ids[c["id"]] == 1 and exact(c, dict(p, id=c["id"]))
                   for c, p in zip(matches, panels, strict=True)):
            continue
        controls.extend(probes)
        for i, edge in enumerate(("start", "end")):
            peer, test = matches[2*i:2*i+2]
            dimension = 0 if test["context"]["width"] == 2 else 1
            results[test["id"]] = dict(
                rule="static-baseline-overflow-limit",
                spec="https://www.w3.org/TR/2026/WD-css-align-3-20261008/#auto-safety-position",
                baseline="https://www.w3.org/TR/css-align-3/#baseline-values",
                position="https://www.w3.org/TR/css-position-3/#original-cb",
                issue="https://github.com/w3c/csswg-drafts/issues/11934",
                axis="xy"[dimension], fallback="safe self-"+edge, subject=6,
                static_and_imcb=[66, 68], original_and_limit=[65, 69],
                aligned=test["actual"][-1][dimension], fitting_subject_1px=probes[4*i+1][1][-1][dimension],
                reference=peer["actual"][-1][dimension],
                start_control=matches[0]["id"], end_control=matches[2]["id"], control_file=first)
    return results if run_controls(controls) else {}
