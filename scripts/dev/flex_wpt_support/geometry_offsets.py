"""Convert native border boxes to check-layout-th.js CSSOM View metrics."""
import math

from .geometry_boxes import EDGES, pixels
from .geometry_relations import exact

_KEYS = {
    "data-offset-x": (0, "offset"), "data-offset-y": (1, "offset"),
    "data-expected-width": (2, "offset"), "data-expected-height": (3, "offset"),
    "data-expected-client-width": (2, "client"), "data-expected-client-height": (3, "client"),
    "data-expected-bounding-client-rect-width": (2, "rect"),
    "data-expected-bounding-client-rect-height": (3, "rect"),
}


def body_margins(styles):
    if not styles:
        raise ValueError("empty CSS cascade")
    html, body = styles[0].get("wrapper", [{}, {}])
    if any(key.startswith(("border-", "padding-")) or key in {"position", "transform"}
           for style in (html, body) for key in style):
        raise ValueError("nontrivial document offset")
    return {side: pixels(body.get("margin-" + side, "8px")) +
            pixels(html.get("margin-" + side, "0px")) for side in EDGES}


def metrics(nodes, styles, index, root, number):
    node = nodes[index]
    for attr, value in node["attrs"].items():
        if (not attr.startswith("data-") or attr.startswith("data-test")
                or attr == "data-expected-display"):  # Separate native CSSOM query.
            continue
        if attr not in _KEYS or not value:
            raise ValueError("unsupported checkLayout metric: " + attr)
        axis, mode = _KEYS[attr]
        metric = dict(key=attr, axis=axis, mode=mode, value=float(value), box=number,
                      index=index - root, line=node["line"])
        if not math.isfinite(metric["value"]):
            raise ValueError("nonfinite metric")
        if axis < 2:
            ancestor = node["parent"]
            while ancestor >= root and "position" not in styles[ancestor]:
                ancestor = nodes[ancestor]["parent"]
            if ancestor >= root:
                side = "left" if axis == 0 else "top"
                metric["relative_to"] = ancestor - root
                metric["adjust"] = -pixels(styles[ancestor].get(f"border-{side}-width", "0px"))
            elif ancestor == -1:
                metric["body"] = True
            elif (ancestor == root - 1 and styles[ancestor].get("position") == "relative"
                  and not nodes[ancestor]["text"].strip()
                  and not styles[ancestor].keys() - {"position", "selected", "wrapper", "display"}
                  and styles[ancestor].get("display", "block") in ("block", "grid")
                  and styles[root].get("display") == "flex"
                  and not {"position", "float"} & styles[root].keys()):
                # Top margin collapses with the empty first edge. Inline
                # margins move the static box, but not an explicit inset
                # resolved against the positioned wrapper.
                metric["relative_to"] = 0
                if axis == 0 and not (styles[index].get("position") == "absolute" and "left" in styles[index]):
                    metric["adjust"] = pixels(styles[root].get("margin-left", "0px"))
            else:
                raise ValueError("non-local offset parent")
        elif mode == "client":
            metric["adjust"] = -sum(pixels(styles[index].get(f"border-{edge}-width", "0px"))
                                    for edge in (("left", "right") if axis == 2 else ("top", "bottom")))
        yield metric


def document_flow(nodes, styles, roots, horizontal_only=False):
    others = [n for i, n in enumerate(nodes[:max(roots)]) if n["parent"] == -1 and i not in roots]
    if horizontal_only and all(not styles[i].get("float") and not styles[i].get("direction")
                               for i in range(max(roots) + 1) if nodes[i]["parent"] == -1):
        # Normal flow of earlier blocks only advances y; x still starts at
        # the content edge of the body. No wrapping floats may intervene.
        others = []
    if any(n["attrs"].get("id") != "log" or n["text"].strip() for n in others):
        raise ValueError("non-flex siblings before body offsets")
    if any(nodes[r]["parent"] != -1 for r in roots):
        raise ValueError("non-local document offset")
    floats = {styles[r].get("float", "none") for r in roots}
    if floats not in ({"left"}, {"none"}):
        raise ValueError("mixed or right floats")
    if any(styles[r].get("display") == "inline-flex" and not styles[r].get("float") for r in roots):
        raise ValueError("inline baseline offset")
    return "float" if floats == {"left"} else "block"


def _origins(case, results):
    if not case.get("flow"):
        return [(0, 0)] * len(results)
    body = case["body"]
    x, y = body["left"], body["top"]
    result = []
    for index, (box, frames) in enumerate(zip(case["boxes"], results, strict=True)):
        if index >= case["flow_count"]:
            result.append((0, 0))
            continue
        dx, dy, width, height = frames[0]
        left, right, top, bottom = (box.get("margin_" + edge, 0) for edge in EDGES)
        if any(m == "auto" or m < 0 for m in (left, right, top, bottom)) or top:
            raise ValueError("unsupported root margin collapse")
        result.append((x + left - dx, y + top - dy))
        if case["flow"] == "float":
            x += width + left + right
            if x > 800 - body["right"]:
                raise ValueError("float row requires wrapping")
        else:
            y += height + bottom
    return result


def compare(case, results):
    try:
        if not case["expected"] or len(results) != len(case["boxes"]):
            raise ValueError("missing measurements")
        for frames, count in zip(results, case["counts"], strict=True):
            if len(frames) != count:
                raise ValueError("incorrect native node count")
            for frame in frames:
                if len(frame) != 4 or not all(map(math.isfinite, frame)) or min(frame[2:]) < 0:
                    raise ValueError("invalid native geometry")
        if case.get("exact"):
            return exact(case, results)
        origins = _origins(case, results)
        actual, mismatches = [], []
        for check in case["expected"]:
            axis, which = check["axis"], check["box"]
            frames = results[which]
            value = frames[check["index"]][axis] + check.get("adjust", 0)
            if "relative_to" in check:
                value -= frames[check["relative_to"]][axis]
            elif check.get("body"):
                value += origins[which][axis]
            if check["mode"] != "rect":
                value = math.floor(value + .5)
            actual.append(value)
            # WPT assert_tolerance uses strictly less than one CSS pixel.
            if abs(value - check["value"]) >= 1:
                mismatches.append({**check, "actual": value})
        return dict(status="failed" if mismatches else "passed", actual=actual,
                    mismatches=mismatches)
    except (IndexError, TypeError, ValueError, OverflowError, KeyError) as exc:
        return dict(status="failed", reason=str(exc), actual=results)
