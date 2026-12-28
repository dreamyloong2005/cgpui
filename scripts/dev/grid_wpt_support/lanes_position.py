"""Level 3 isolated abspos fixtures; never read used browser geometry."""
from hashlib import sha256
import math
import re

from . import boxes, lanes_position_panels, protocol, reference
from .parsing_cases import case
from .reftest_header import DiagramFixture, caption, stylesheet

PREFIX = "grid-lanes/abspos/"
COLUMN = PREFIX+"column-grid-lanes-positioned-item-dynamic-change.html"
ROW = PREFIX+"row-grid-lanes-positioned-item-dynamic-change.html"
QUERY = PREFIX+"grid-lanes-stretch-oof-container-query.html"
MUTATE = PREFIX+"grid-lanes-stretch-oof-container-query-dynamic.html"
SCROLL = PREFIX+"column-grid-lanes-out-of-flow-004.html"
HASHES = {
    COLUMN: "dcb05cc45dfb5a043a2cf604acebee3295542a57d7c9ef9b8ab6324b5da25546",
    ROW: "bbb656b41f44282fd310519e7c6fc1f18387215ce456247064cb5ad03560ce41",
    QUERY: "b171f97e84f742cc2829b0dc8a5147ed78b50de2788ebcbbf9c8213e3908595d",
    MUTATE: "d55f2254dafd61e46a06c477664cb5c1596580e87c0d34bde10dc3791725e64b",
}
CONDITION = re.compile(r"@container\s*\(min-height:\s*100px\)\s*\{\s*#cb-(escape|capture)\s*"
                       r"\{\s*position:\s*(static|relative);\s*\}\s*\}")


def source(path, grid):
    name = path.relative_to(grid).as_posix()
    if name in HASHES and sha256(path.read_bytes()).hexdigest() != HASHES[name]:
        raise ValueError("unreviewed lane positioning program")
    f = DiagramFixture(path, grid)
    if (f.stack or f.special or f.loose_text or (f.executable or any(f.document_attrs.values())) and name not in HASHES):
        raise ValueError("unexpected lane positioning shell")
    css = "\n".join(f.css)
    if name in (QUERY, MUTATE):
        # Preserve both branches for the native host. CSSOM would apply
        # the condition using a browser layout of the wrong (initial) tree.
        if CONDITION.findall(css) != [("escape", "static"), ("capture", "relative")]:
            raise ValueError("unreviewed lane query condition")
        css = CONDITION.sub("", css)
    if "-lanes-oof-" in name:
        inline = [n["attrs"].get("style", "") for n in f.nodes]
        if (css.lower().count("outline") != 1 or not re.search(r"outline:\s*1px solid black;", css)
                or any("outline" in s.lower() for s in inline)):
            raise ValueError("unexpected positioned panel outline")
    if "track-reverse" in name and "tentative" in name:
        # Each reviewed stylesheet contains an obsolete fallback adjacent
        # to the current property. Require agreement AND verify the surviving
        # computed direction before emitting the native declaration.
        axis, legacy = ("row", "column") if "/row-" in name else ("column", "row")
        rule = rf"(grid-lanes-direction:\s*{axis} track-reverse;)\s*grid-auto-flow:\s*{legacy}-reverse;"
        css, count = re.subn(rule, r"\1", css)
        if count != 1:
            raise ValueError("unpaired track-reverse declarations")
    return dict(selector="*", nodes=f.nodes, css=stylesheet([css]), check_wrapper=True, images={})


def root_case(node, root, parent=None):
    if root.get("display") not in ("grid-lanes", "grid") or node["text"].strip(reference.SPACE):
        raise ValueError("unexpected lane position root")
    lanes = root["display"] == "grid-lanes"
    context = boxes.root_box(root, parent or {})
    for d in reference.SIDES:
        if value := root.get("border-"+d+"-width"):
            context["border_"+d] = boxes.px(value)
    declarations = boxes.template(root)
    if lanes:
        rows = "grid-template-rows" in root
        if rows == ("grid-template-columns" in root):
            raise ValueError("ambiguous lane axis")
        context.update(lane_rows=rows, grid_profile=1)
        if "grid-lanes-direction" in root:
            declarations += ";grid-lanes-direction:"+root["grid-lanes-direction"]
    return case(node["line"], "reftest", declarations, context=context, children=[],
                property="lane-position" if lanes else "lane-position-grid")


def requests(nodes, styles, ref, css, match, name):
    if any("image" in n for n in nodes+ref):
        raise ValueError("unsupported positioned bitmap")
    a, start = caption(nodes, styles)
    b, first = caption(ref, css)
    if a != b:
        raise ValueError("mismatched lane positioning caption")
    if name in HASHES or name == SCROLL:
        from . import lanes_position_changes
        rows = lanes_position_changes.panels(nodes, styles, start, ref, css, first, name, root_case)
    elif start or first:
        raise ValueError("unexpected positioning caption")
    elif "-oof-" in name:
        rows = lanes_position_panels.panels(nodes, styles, ref, css, name, root_case)
    else:
        from . import lanes_position_wrapped
        rows = [lanes_position_wrapped.pair(nodes, styles, ref, css, root_case)]
    return [row | dict(reference=match, panel_index=i) for i, row in enumerate(rows)]


def _read(data, count):
    values = list(map(float, data.split()))
    if (len(values) != 4*count or not all(map(math.isfinite, values))
            or any(v < 0 for i, v in enumerate(values) if i%4 >= 2)):
        raise ValueError("invalid lane positioning snapshot")
    return [values[k:k+4] for k in range(0, len(values), 4)]


def compare(row, value, references):
    try:
        count = 1+len(list(protocol.flatten(row["children"])))
        baseline = {}
        if row.get("context", {}).get("inline_baseline"):
            if len(references) != 1 or references[0][0] != "ok":
                raise ValueError("missing inline reference")
            a, _, value = value.partition(" ")
            b, _, ref = references[0][1].partition(" ")
            if not all(map(math.isfinite, (float(a), float(b)))):
                raise ValueError("invalid inline baseline")
            baseline = dict(actual_baseline=float(a), expected_baseline=float(b))
            references = [("ok", ref)]
        actual = _read(value, count)
        if "reference_case" in row:
            if (len(references) != 1 or references[0][0] != "ok" or
                    protocol.request(0, row) == protocol.request(0, row["reference_case"])):
                raise ValueError("missing independent ordinary Grid snapshot")
            target = _read(references[0][1], count)
            if row.get("absent_resource"):
                from . import lanes_track_images
                return lanes_track_images.compare(row, actual, target)
            if "named_label_order" in row:
                from .lanes_placement_names import match_labels
                target = match_labels(target, row["named_label_order"])
        else:
            target = row["expected_boxes"]
        if row.get("nonempty_labels") and any(min(rect[2:]) <= 0 for rect in actual+target):
            raise ValueError("missing native label measurement")
        differing = sum(a != b for a, b in zip(actual, target, strict=True))
        mismatch = differing or baseline.get("actual_baseline") != baseline.get("expected_baseline")
        return dict(status="failed" if mismatch else "passed", actual=actual, expected_boxes=target, **baseline,
                    comparison="exact border boxes with matched static paint and text", differing_boxes=differing)
    except ValueError as error:
        return dict(status="failed", error=str(error))
