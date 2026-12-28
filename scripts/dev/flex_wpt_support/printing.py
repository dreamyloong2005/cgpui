"""Paginated nested floats, compared with independent continuous block references."""
from math import ceil, isfinite
import re

from . import print_image
from .position_source import declarations
from .reference_pixels import raster
from .reference_source import Diagram, local_pair

COLORS = {"green": 0x008000, "red": 0xff0000, "black": 0}


def inches(text):
    if not re.fullmatch(r"[0-9]+(?:\.[0-9]+)?in", text):
        raise ValueError("physical page dimension required")
    return float(text[:-2]) * 96


def sheet(doc):
    source, = doc.styles
    source = re.sub(r"/\*.*?\*/", "", source, flags=re.S).strip()
    rules = {}
    while source:
        rule = re.match(r"([^{}]+)\{([^{}]*)\}\s*", source)
        if not rule or rule[1].strip() in rules:
            raise ValueError("unexpected print rule")
        rules[rule[1].strip()] = dict(declarations(rule[2]))
        source = source[rule.end():]
    if (doc.caption or rules.pop("html, body") != {"margin": "0"} or
            rules.pop(":root") != {"print-color-adjust": "exact"}):
        raise ValueError("unsupported print canvas")
    page = rules.pop("@page")
    width, height = map(inches, page.pop("size").split())
    margin = inches(page.pop("margin"))
    if page or not 0 <= margin * 2 < min(width, height) or max(width, height) > 600:
        raise ValueError("unexpected page setup")
    return (width - 2 * margin, height - 2 * margin, margin), rules


def painted(rules, node, floating):
    if node["children"] or node["attrs"].keys() != {"id"}:
        raise ValueError("unsupported print target")
    props = rules.pop("#" + node["attrs"]["id"])
    if floating and props.pop("float") != "left":
        raise ValueError("expected a left float")
    w, h = (inches(props.pop(k)) for k in ("width", "height"))
    color = COLORS[props.pop("background")]
    if props or rules or min(w, h) <= 0:
        raise ValueError("unsupported float style")
    return w, h, color


def build(test, target):
    page, rules = sheet(test)
    reference_page, control = sheet(target)
    if page != reference_page:
        raise ValueError("different page formats")
    width, height, margin = page
    reference, = target.roots
    w, h, color = painted(control, reference, False)
    if w > width or h > 128 * height:
        raise ValueError("reference exceeds print surface")
    expected = [[[margin, margin, w, min(h - i * height, height), color]] for i in range(ceil(h / height))]
    node, = test.roots
    if node["attrs"].keys() != {"id"}:
        raise ValueError("expected a flex root")
    style = rules.pop("#" + node["attrs"]["id"])
    if style != {"display": "flex", "flex-wrap": "nowrap", "flex-direction": "column"}:
        raise ValueError("unsupported fragmented container")
    root = dict(available_width=width, style=";".join(k + ":" + v for k, v in style.items()))
    index, parent = 1, root
    while len(node["children"]) == 1 and not node["children"][0]["attrs"]:
        node, = node["children"]
        child = {}
        parent["children"] = [child]
        parent = child
        index += 1
    if index < 2 or len(node["children"]) not in (1, 2):
        raise ValueError("expected a nested float")
    w, h, ink = painted(rules, node["children"][0], True)
    if w > width:
        raise ValueError("horizontal page overflow")
    parent["children"] = [dict(width=w, height=h, float_left=True)]
    if len(node["children"]) == 2:
        clear = node["children"][1]
        if clear["attrs"] != {"style": "clear:both"} or clear["children"]:
            raise ValueError("unsupported float sibling")
        # A zero-height block after a single left float starts a new line.
        parent["children"].append(dict(height=0))
    return dict(kind="print", box=root, index=index, sheet=page, ink=ink,
                expected=expected, comparison="all-page-solid-rgb")


def collect(path, row):
    try:
        (ref, relation), = row["references"]
        if relation == "!=":
            case = print_image.build(path, row, ref)
        elif relation == "==":
            case = build(*local_pair(path, row, ref, Diagram))
        else:
            raise ValueError("unexpected print relation")
        return [dict(case, name=path.name, reference=ref)]
    except (ValueError, KeyError, IndexError, OSError, TypeError) as exc:
        return [dict(kind="unsupported", name=path.name, reason="print: " + str(exc))]


def compare(case, answer):
    if case.get("comparison") == "nonblank-image-pages":
        return print_image.compare(case, answer)
    rects = list(map(float, answer.split()))
    if not rects or len(rects) % 9 or len(rects) > 9 * 128 or not all(map(isfinite, rects)):
        raise ValueError("incomplete page set")
    width, height, margin = case["sheet"]
    actual, draws = [], []
    for x, y, w, h, cx, cy, cw, ch, rgb in zip(*[iter(rects)] * 9):
        if (min(w, h, cw, ch) < 0 or min(cx, cy) < margin or cx+cw > margin+width or cy+ch > margin+height
                or not rgb.is_integer() or not 0 <= rgb <= 0xffffff):
            raise ValueError("invalid printed draw")
        left, top = max(x, cx), max(y, cy)
        right, bottom = min(x+w, cx+cw), min(y+h, cy+ch)
        draws.append(dict(bounds=[x, y, w, h], clip=[cx, cy, cw, ch], rgb=int(rgb)))
        actual.append([[left, top, right-left, bottom-top, int(rgb)]] if right > left and bottom > top else [])
    expected = case["expected"]
    matches = len(actual) == len(expected) and all(raster(a) == raster(b) for a, b in zip(actual, expected))
    return dict(status="passed" if matches else "failed", actual=actual, draws=draws, pages=len(actual))
