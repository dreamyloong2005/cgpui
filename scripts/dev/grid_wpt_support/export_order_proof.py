"""Grid 1 §10.6 / Grid 2 §11.6: grid-order synthesis vs the editor's draft.

Only the first-baseline hosts differ. Preserve the inline-block last-baseline
control, both paint orders, and the WPT failure for every mismatched frame.
"""
from hashlib import sha256

from . import grid_panels, protocol

NAME = "alignment/grid-container-baseline-item-without-baseline-001.html"
REF = NAME.replace(".html", "-ref.html")
PIN = "6321088dbe83547dfd206ac5fdd6d2a6811b512d670f7d126af39314aaedb416"
# Source and reference lines, host, baseline selection, and extra row.
HOSTS = ((41, 45, "inline-block", True, False),
         (47, 50, "inline-block (baseline-source:first)", False, True),
         (55, 58, "table-cell", False, False),
         (61, 64, "inline-flex", False, False))
EM, COLUMN, BOTTOM = 20, 40, 30
ASCENT = EM * 4 // 5  # Ahem
SECOND_PADDING = 5


def _native(last, second, top, empty):
    # No alignment group. The first occupied row starts with an empty
    # 40px-wide box, followed by a one-line text box in column two.
    context = dict(padding_bottom=BOTTOM, em=EM, border_top=top, stroke_r=128, stroke_g=128,
                   stroke_b=128, fill_r=211, fill_g=211, fill_b=211)
    if last:
        context["last_line"] = True
    line = dict(declarations="", min_content=EM, max_content=EM, space_width=EM, line_height=EM,
                vertical=False, vertical_rl=False, sideways=False, word_0=EM, glyph_r=0, glyph_g=0, glyph_b=0)
    children = [dict(declarations="", height=empty, fill_r=0, fill_g=0, fill_b=255), line]
    row = max(empty, EM)
    end = top + row
    glyph = [COLUMN, top, EM, EM, 0, 0, 0]
    items = [[0, top, COLUMN, empty, 0, 0, 255], glyph]
    last_line = top + ASCENT
    if second:
        children.append(dict(line, declarations="grid-column-start:1;grid-column-end:3",
                             padding_top=SECOND_PADDING))
        items.append([0, end + SECOND_PADDING, EM, EM, 0, 0, 0])
        last_line = end + SECOND_PADDING + ASCENT
        end += SECOND_PADDING + EM
    # Published rule: synthesize the first item's alphabetic baseline
    # from its under border. For last, the final item has a real line.
    frame = [2 * COLUMN, end + BOTTOM, last_line if last else top + empty]
    layers = [[0, 0, *frame[:2], 211, 211, 211], [0, 0, 2 * COLUMN, top, 128, 128, 128], *items]
    query = dict(kind="reftest", declarations=f"display:grid;grid-template-columns:{COLUMN}px {COLUMN}px",
                 property="grid-panel", context=context, children=children)
    return query, frame, layers


def _reference(second):
    # In the reference block only the X with margin-left:40px is in
    # normal flow: both the empty box and the optional next X are abspos.
    top, width, height = 5, 80, 65 if second else 40
    frame = [width, top + height + BOTTOM, top + ASCENT]
    layers = [[0, 0, width, frame[1], 211, 211, 211], [0, 0, width, top, 128, 128, 128],
              [40, top, EM, EM, 0, 0, 0], [0, top, 40, 40, 0, 0, 255]]
    if second:
        layers.append([0, top + 45, EM, EM, 0, 0, 0])
    return frame, layers


def _panel(index, case_id):
    line, _, _, last, second = HOSTS[index]
    query, frame, actual = _native(last, second, 5, 40)
    target, reference = _reference(second)
    result = dict(query, id=case_id, file=NAME, reference=REF, panel_index=index, line=line, expected=[],
                  frame=frame, actual=actual, expected_frame=target, expected_rectangles=reference,
                  comparison_scale=1, differing_pixels=0, first_difference=None, status="passed")
    if frame != target:
        result.update(status="failed", error="different panel geometry")
    return result


def _controls():
    # Vary both the border and the empty item's height. Only the first
    # baseline and a second-row last baseline should track that height.
    probes = [_native(last, second, 7, 32) for second in (False, True) for last in (False, True)]
    outputs = protocol.run([q for q, _, _ in probes])
    if len(outputs) != len(probes):
        return False
    for (_, frame, paint), (status, raw) in zip(probes, outputs, strict=True):
        try:
            if status != "ok" or grid_panels._read(raw) != (frame, paint):
                return False
        except ValueError:
            return False
    return True


def _exact(value, expected):
    # JSON integer and float coordinates are interchangeable. Boolean
    # transport flags are not coordinates (Python normally equates True to 1).
    if isinstance(expected, dict):
        return (isinstance(value, dict) and value.keys() == expected.keys() and
                all(_exact(value[k], v) for k, v in expected.items()))
    if isinstance(expected, list):
        return (isinstance(value, list) and len(value) == len(expected) and
                all(_exact(a, b) for a, b in zip(value, expected, strict=True)))
    return isinstance(value, bool) == isinstance(expected, bool) and value == expected


def verify(grid, checks):
    panels = [c for c in checks if c.get("file") == NAME]
    if not grid or len(panels) != len(HOSTS):
        return {}
    try:
        data = (grid/NAME).read_bytes() + b"\0" + (grid/REF).read_bytes()
    except OSError:
        return {}
    if sha256(data).hexdigest() != PIN:
        return {}
    first = panels[0].get("id")
    if type(first) is not int or first < 0:
        return {}
    evidence = {}
    for i, case in enumerate(panels):
        panel = _panel(i, first + i)
        if type(case.get("id")) is not int or type(case.get("panel_index")) is not int or not _exact(case, panel):
            return {}
        if panel["status"] == "passed":
            continue
        _, reference_line, host, _, _ = HOSTS[i]
        evidence[case["id"]] = dict(
            rule="grid-order-before-synthesis",
            spec="https://www.w3.org/TR/2025/CRD-css-grid-2-20250326/#grid-baselines",
            level1="https://www.w3.org/TR/2025/CRD-css-grid-1-20250326/#grid-baselines",
            editor_draft="https://drafts.csswg.org/css-grid-2/#grid-baselines",
            host=host, reference_line=reference_line, last_baseline_control_id=first,
            synthesized_first=panel["frame"][2], first_natural=panel["expected_frame"][2])
    return evidence if _controls() else {}
