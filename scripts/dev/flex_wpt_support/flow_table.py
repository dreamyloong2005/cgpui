"""Paired Flex/table subjects and their authored independent controls."""
from copy import deepcopy
import re

from grid_wpt_support import cascade
from . import flow_table_boxes, flow_table_source, flow_table_spans
from .reference_pixels import compare_ink
from .flow_table_paint import page
from .css_records import query

_FAMILY = re.compile(r"(?:table-(?:as-item-(?:specified-height-\d+|percent-width-cell-\d+|change-cell)|"
                     r"flex-item-(?:borders|min-width)-\d+|item-flex-percentage-(?:min-)?width)|"
                     r"(?:item-with-)?table-with-infinite-max-intrinsic-width|fixed-table-layout-[\w-]+|"
                     r"flexbox-table-fixup-\d+|flexbox_table-fixed-layout|"
                     r"flexbox_rowspan(?:-overflow(?:-automatic)?)?)\.x?html")
_PREFIX = "/css/css-flexbox/"


def _case(path, row, browser):
    if path.name.startswith("flexbox_rowspan"):
        return flow_table_spans.collect(path, row, browser)
    (ref, match), = row["references"]
    local = _PREFIX + path.stem + "-ref" + path.suffix
    if (match != "==" or any(v["metadata"] for v in row["variants"]) or ref not in
            {local, "/css/reference/blank.html", "/css/reference/ref-filled-green-100px-square.xht",
             "/css/reference/ref-filled-green-100px-square-only.html"}):
        raise ValueError("unsupported table reference or metadata")
    caption, sources = flow_table_source.document(path, row["references"])
    title, (target,) = flow_table_source.document(path.parents[2] / ref.lstrip("/"), [])
    if caption != title or not browser:
        raise ValueError("caption differs or missing CSS cascade")
    inputs = sources + ([target] if target["nodes"] else [])
    computed = cascade.computed_styles(inputs, browser)
    if len(inputs) != len(computed):
        raise ValueError("missing table styles")
    if target["nodes"]:
        caption_style = computed[-1][:target["start"]]
        wrapper = computed[-1][0].get("wrapper")
        for source, styles in zip(sources, computed[:-1], strict=True):
            if (styles[:source["start"]] != caption_style or styles[0].get("wrapper") != wrapper):
                raise ValueError("different caption or containing-block styles")
    if target["nodes"]:
        controls, paint = flow_table_boxes.build(target, computed.pop())
    else:
        controls, paint = [], []
        if ref != "/css/reference/blank.html":
            raise ValueError("missing table reference contents")
    panels = [flow_table_boxes.build(s, c) for s, c in zip(sources, computed, strict=True)]
    boxes, layers = panels[-1]
    if not boxes or not any(s.get("display") == "flex" for s in computed[-1]):
        raise ValueError("no native flex panel")
    if not any(n["tag"] in ("td", "table", "tbody") or s.get("display") == "table"
               for n, s in zip(sources[-1]["nodes"], computed[-1], strict=True)):
        raise ValueError("missing table formatting subject")
    case = dict(kind="flows", comparison="table-control-rgb", name=path.name, reference=ref,
                boxes=boxes+controls, layers=layers, surface=dict(table=paint, caption=bool(caption)))
    probes = []
    for layer in layers + paint:
        for item in layer["ink"]:
            label = item.get("label", {})
            if "probe" in label:
                item["advance"] = len(probes)
                probes.append(label.pop("probe"))
    case["boxes"].extend(probes)
    case["expected"] = deepcopy(paint)
    if len(panels) > 1:
        before, _ = panels[0]
        if before == boxes or len(before) != len(boxes):
            raise ValueError("missing table mutation")
        case["before"] = before
    checks = [case]
    for i, n in enumerate(sources[-1]["nodes"]):
        p = n["parent"]
        if p >= 0 and computed[-1][p].get("display") == "flex" and n["tag"] in ("td", "tbody"):
            # The XHTML fixture has internal table boxes as direct items.
            # Check native CSS Display blockification as well as geometry.
            mode = "table-cell" if n["tag"] == "td" else "table-row-group"
            checks.append(query(n["line"], "cascade", "display",
                                ["display:flex", "display:" + mode], "block", label=f"item {i}"))
    return checks


def collect(path, row, browser):
    if (row.get("type") != "reftest" or not _FAMILY.fullmatch(path.name)
            or row.get("urls") != [_PREFIX + path.name]):
        return []
    try:
        return _case(path, row, browser)
    except (ValueError, IndexError, TypeError, KeyError, OSError) as error:
        return [dict(kind="unsupported", name=path.name, reason=f"table flow: {error}")]


def compare(case, results):
    if "spanning" in case:
        return flow_table_spans.compare(case, results)
    count = len(case["layers"])
    limit = count + len(case["expected"])
    advances = []
    for run in results[limit:]:
        if len(run) != 1 or min(run[0][2:]) <= 0:
            raise ValueError("invalid native label measurement")
        advances.append(run[0][2])
    ink, actual = page(case["layers"], results[:count], advances)
    reference, expected = page(case["expected"], results[count:limit], advances)
    verdict = compare_ink(dict(expected=reference), ink)
    verdict.update(observed_labels=actual, reference_labels=expected, reference_ink=reference)
    if expected != actual:
        verdict.update(status="failed", reason="different label positions or dashed outlines")
    return verdict
