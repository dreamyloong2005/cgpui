"""Verify coordinated margin edges independently of the native baseline solver."""
from copy import deepcopy
from hashlib import sha256
import re

from . import pixels, protocol

# SHA-256 of test, NUL, reference. Bind the limited CSS model below to the
# reviewed stylesheets, *not* the geometry, failing check ids or run order.
PIN = {f"alignment/grid-item-content-baseline-00{i}.html": digest for i, digest in enumerate((
    "4fd5cc82f9ad4b3e458147b89615477844ee252ed0590e53c7b2c8d6927ceab1",
    "7be3d52263c5f266f6493e21bedafcbbf5939bb10afcd643e78d494e669bb1a7",
    "6da4ffa910c299a470c2c05c6bebf0569731ec71736d4391d2f0a98fa0c921c7",
    "86e584e73021c4f2350a5c0897d8c83c08bdb3e43312819559d51698a382493c",
), 1)}
MODES = {"vl": "vertical-lr", "vr": "vertical-rl"}
BLACK = [0, 0, 0]


def _box(border):
    return {k + "_" + d: x for k, x in (("padding", 1), ("border", border))
            for d in ("left", "right", "top", "bottom")} | dict(stroke_r=0, stroke_g=0, stroke_b=0)


def _request(line, sheet, reference):
    # Only handle parallel vertical subjects with block flow opposite to
    # the Grid's physical track progression. Reject changes to either tree.
    root = re.fullmatch(r'<div class="grid (e )?(c hl|vl|vr)">(.+)</div>', line)
    if not root:
        raise ValueError("unsupported grid")
    end, mode, content = root.groups()
    columns = mode == "c hl"
    rl = mode != "vr"
    start, stop = ("right", "left") if rl else ("left", "right")
    x, y = "100px" if b"grid: 100px /" in sheet else "auto", "repeat(4, auto)"
    col, row = (x, y) if columns else (y, x)
    css = f"display:grid;grid-template-columns:{col};grid-template-rows:{row}"
    if end:
        css += (";justify-content:end" if columns else "") + ";align-content:end"
    if not columns:
        css += f";writing-mode:{MODES[mode]};text-orientation:sideways"
    tags = re.findall(r'<span (?:style="([^"]*)" )?class="([^"]+)">([A-Z](?:<br>[A-Z])?)</span>', content)
    if len(tags) not in (2, 3):
        raise ValueError("unsupported group")
    first = len(tags) == 3
    children = []
    for i, (style, classes, text) in enumerate(tags):
        names = classes.split()
        if ("fb" if first else "lb") not in names or ("vr" if rl else "vl") not in names:
            raise ValueError("unsupported writing mode")
        align = "baseline" if first else "last baseline"
        # 'self-stretch' in the reference is invalid, preserving the
        # underlying baseline self-alignment. Only the source stretches.
        position = align if reference else ("stretch" if "s" in names else "self-start" if first else "self-end")
        decl = f"align-self:{position};justify-self:{position};writing-mode:vertical-{'rl' if rl else 'lr'}"
        if not reference:
            decl += ";align-content:" + align
        child = _box(1) | dict(declarations=decl, vertical=True, vertical_rl=rl, rtl_lines=False,
                               hard_lines=text.count("<br>")+1, text_em=(20, 30, 10)[i],
                               visibility_hidden=False, ink_r=0, ink_g=0, ink_b=0)
        for key, side, padding, margin in (("pbs", start, 15, 5), ("pbe", stop, 7, 3)):
            if key in names:
                child["padding_" + side] += padding
                child["margin_" + side] = margin
        for prop, size in re.findall(r"(padding-block-start|padding-block-end|width):(\d+)(?:px)?;", style):
            if prop == "width":
                child["width"] = int(size)
            else:
                child["padding_" + (start if prop.endswith("start") else stop)] = 1 + int(size)
        color = [0, 255, 0] if b"background: lime;" in sheet else [192]*3
        fill = "content_fill_" if b"background: content-box silver;" in sheet else "fill_"
        child.update({fill+k: v for k, v in zip("rgb", color)})
        children.append(child)
    return dict(kind="reftest", property="baseline-grid", expected=[], context=_box(2),
                declarations=css, children=children)


def _frame(x, y, w, h, t):
    return [[x, y, w, t, *BLACK], [x+w-t, y+t, t, h-2*t, *BLACK],
            [x, y+h-t, w, t, *BLACK], [x, y+t, t, h-2*t, *BLACK]]


def _model(query, reference):
    children = query["children"]
    rl = children[0]["vertical_rl"]
    first = len(children) == 3
    right = rl == first  # block-start of vertical-rl or block-end of vertical-lr
    edge = "right" if right else "left"
    # Sideways Ahem: the alphabetic baseline is 4/5 em from the right.
    distances = [b.get("margin_"+edge, 0) + b["padding_"+edge] +
                 b["text_em"]*(4 if right else 1)//5 for b in children]
    shims = [max(distances)-d for d in distances]
    widths = [b.get("width", b["text_em"]*b["hard_lines"]) + b["padding_left"] + b["padding_right"]
              for b in children]
    intrinsic = max(width + shim + b.get("margin_left", 0) + b.get("margin_right", 0)
                    for b, width, shim in zip(children, widths, shims))
    css = query["declarations"]
    fixed = re.search(r"grid-template-(?:rows|columns):(\d+)px", css)
    track = int(fixed[1]) if fixed else intrinsic
    # Align §§4.2, 4.4, 9.3: the fallback is physical self-start/end
    # for the entire aligned group. If that is the Grid's end and the
    # margin-box union overflows, move the group to container start.
    grid_right = "writing-mode:vertical-rl" in css
    shift = max(0, intrinsic-track) if reference and right != grid_right else 0
    insets = [s-shift if reference else 0 for s in shims]
    height = sum(b["text_em"] + 2 for b in children)
    paint = _frame(0, 0, track+6, height+6, 2)
    y = 3
    for b, width, shim, external in zip(children, widths, shims, insets, strict=True):
        # Grid 2 §12.5 includes both shims in sizing. Align §9.3 inserts
        # the content shim *inside* and the self shim outside the border.
        internal = 0 if reference else shim
        w = track if "self:stretch" in b["declarations"] else width+internal
        inset = b.get("margin_"+edge, 0) + external
        x = 3 + (track-inset-w if right else inset)
        em = b["text_em"]
        if "fill_r" in b:
            paint.append([x, y, w, em+2, *(b["fill_"+k] for k in "rgb")])
        paint.extend(_frame(x, y, w, em+2, 1))
        left = x+b["padding_left"]+(0 if right else internal)
        end = x+w-b["padding_right"]-(internal if right else 0)
        if "content_fill_r" in b:
            paint.append([left, y+1, end-left, em, *([192]*3)])
        for j in range(b["hard_lines"]):
            paint.append([end-(j+1)*em if rl else left+j*em, y+1, em, em, *BLACK])
        y += em+2
    return paint, dict(track=track, edge=edge, baseline_distance=max(distances)-shift, shims=shims,
                       intrinsic=intrinsic, safe_overflow=shift, margin_insets=insets)


def _controls(actual, expected, reference):
    # Keep the authored items identical while crossing the fit threshold,
    # then restore the original track and remove just the coordinating margin.
    width = reference["intrinsic"]
    tracks = [reference["track"], width-1, width, width+1]
    queries, paints = [], []
    for ref, query in ((False, actual), (True, expected)):
        for track in (*tracks, None):
            q = deepcopy(query)
            if track is None:
                del q["children"][0]["margin_"+reference["edge"]]
            else:
                q["declarations"] = q["declarations"].replace(f'{tracks[0]}px', f'{track}px')
            commands, _ = _model(q, ref)
            queries.append(q)
            paints.append([str(value) for rect in commands for value in rect])
    if paints[len(tracks)] != paints[-1]:
        return
    answers = protocol.run(queries)
    if len(answers) == len(queries) and all(
            status == "ok" and raw.split() == paint for (status, raw), paint in zip(answers, paints, strict=True)):
        return dict(tracks=tracks, matching_without_margin=tracks[0], panels=len(queries))


def _same(a, b):
    if type(a) in (int, float):
        return type(b) in (int, float) and a == b
    if type(a) != type(b):
        return False
    if isinstance(a, dict):
        return a.keys() == b.keys() and all(_same(v, b[k]) for k, v in a.items())
    if isinstance(a, list):
        return len(a) == len(b) and all(map(_same, a, b))
    return a == b


def _panels(data):
    return [(i, line) for i, line in enumerate(data.decode().splitlines(), 1) if line.startswith('<div class="grid')]


def _proof(grid, check):
    name = check["file"]
    ref = name.replace(".html", "-ref.html")
    if check["reference"] != ref or any(type(check[k]) is not int or check[k] < 0 for k in ("id", "baseline_index")):
        return
    a, b = (grid/name).read_bytes(), (grid/ref).read_bytes()
    if sha256(a + b"\0" + b).hexdigest() != PIN[name]:
        return
    index = check["baseline_index"]
    line, source = _panels(a)[index]
    link, target = _panels(b)[index]
    actual = _request(source, a, False)
    expected = _request(target, b, True)
    pa, subject = _model(actual, False)
    pb, reference = _model(expected, True)
    if not any(reference["margin_insets"]) or not any(k.startswith("margin_") for k in actual["children"][0]):
        return
    # Reconstruct the entire assertion including both requests, all paint
    # commands, and the ordinary strict diff. Unknown outcomes fail closed.
    diff = pixels.compare(pa, pb)
    model = dict(actual, id=check["id"], file=name, line=line, reference=ref, baseline_index=index,
                 reference_case=expected | dict(line=link), actual=pa, expected_rectangles=pb, **diff)
    if diff["status"] != "failed" or not _same(model, check):
        return
    if reference["safe_overflow"]:
        controls = _controls(actual, expected, reference)
        if not controls:
            return
        reference.update(native_controls=controls, safety="https://www.w3.org/TR/css-align-3/#overflow-values",
                         fallback="https://www.w3.org/TR/css-align-3/#baseline-values")
    return dict(rule="coordinated-margin-edge", spec="https://www.w3.org/TR/css-align-3/#align-by-baseline",
                grid_spec="https://www.w3.org/TR/css-grid-2/#algo-content", reference_file=ref,
                reference_line=link, subject=subject, reference=reference)


def verify(grid, checks):
    result = {}
    for check in checks:
        if check.get("status") != "failed" or check.get("file") not in PIN:
            continue
        try:
            if evidence := _proof(grid, check):
                result[check["id"]] = evidence
        except (OSError, ValueError, IndexError, KeyError, TypeError):
            continue
    return result
