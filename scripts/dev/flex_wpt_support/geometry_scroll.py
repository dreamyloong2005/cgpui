"""CSSOM View client and reachable content extents with native overlay scrollbars."""
import math
from .geometry_scroll_probe import measure_probe


_KEYS = {"data-expected-scroll-width": 0, "data-expected-scroll-height": 1}


def _closed_select(nodes, styles, index):
    select, option = nodes[index:index + 2]
    css, label = styles[index:index + 2]
    if (select["text"].strip() or len(select.get("offsets", [])) != 1 or
            option["tag"] != "option" or option["parent"] != index or option.get("offsets") or
            option["attrs"] or css.get("font-family") != "Ahem" or label.get("font-family") != "Ahem" or
            label.get("font-size") != css.get("font-size") or css.get("white-space") != "pre" or
            css.get("overflow-x") != "clip" or css.get("overflow-y") != "clip"):
        raise ValueError("unsupported select host")
    # The closed menu displays a single unbreakable label, not an option subtree.
    # Keep the entire Ahem advance (including spaces) inside the clipped border box.
    text = " ".join(option["text"].split())
    if not text.isascii() or not text:
        raise ValueError("unsupported option content")
    nodes[index] = dict(select, text=text.replace(" ", "X"), offsets=[], closed_select=True)
    styles[index] = {k: v for k, v in css.items() if k != "white-space"}


def scroll_hosts(nodes, styles):
    if not any(n["tag"] == "select" for n in nodes):
        return nodes, styles
    result, css, remap = [], [], {-1: -1}
    for i, n in enumerate(nodes):
        if n["tag"] == "option":
            if n["parent"] == -1 or not nodes[n["parent"]].get("closed_select"):
                raise ValueError("unexpected standalone option")
            continue
        if n["tag"] == "select":
            _closed_select(nodes, styles, i)
        remap[i] = len(result)
        result.append(dict(nodes[i], parent=remap[n["parent"]]))
        css.append(styles[i])
    return result, css


def scroll_cases(name, source, styles, body, groups, ends, native_tree):
    nodes = source["nodes"]
    direct = source.get("scroll_assertion")
    probe = measure_probe(source, styles, native_tree, body) if "scroll_probe" in source else None
    if not direct and not probe and not any(_KEYS.keys() & nodes[i]["attrs"].keys() for ids in groups.values() for i in ids):
        return None
    results = []
    for root, indices in groups.items():
        checks = []
        for pos, index in enumerate(indices):
            if probe:
                for check in source["scroll_assertions"][nodes[index]["dom_index"]]:
                    checks.append(dict(check, target=pos))
            elif direct:
                checks.append(dict(direct, target=pos))
            else:
                for key, value in nodes[index]["attrs"].items():
                    if not key.startswith("data-") or key.startswith("data-test"):
                        continue
                    if key not in _KEYS:
                        raise ValueError("mixed scroll and geometry assertions")
                    checks.append(dict(target=pos, axis=_KEYS[key], operation="eq", value=int(value)))
        if not checks:
            raise ValueError("no scroll assertions")
        if styles[root].get("display") == "inline-flex" and styles[root].get("vertical-align") == "bottom":
            # The surrounding baseline is irrelevant to local scroll distances.
            styles[root] = {k: v for k, v in styles[root].items() if k != "vertical-align"}
        box = native_tree(nodes, styles, root, ends[root], body)
        results.append(dict(kind="scroll", name=f"{name} L{nodes[root]['line']} #{len(results)+1}",
                            box=box, indices=[i - root for i in indices], expected=checks))
        if probe:
            results[-1]["probe"] = probe
    return results


def requests(case, request, number):
    prefix = "scroll range " if case.get("signed") else "scroll "
    tree = request(case["box"]).removeprefix("layout ")
    if "before" in case:
        prefix += "relayout "
        tree = request(case["before"]).removeprefix("layout ") + " " + tree
    suffix = " overlay " if case.get("paint_scroll") else " "
    lines = [prefix + number(i) + suffix + tree for i in case["indices"]]
    if "probe" in case:
        lines.append("scroll 0 " + request(case["probe"]).removeprefix("layout "))
    if "line_probe" in case:
        lines.append(request(case["line_probe"]))
    return lines


def compare(case, results):
    if case.get("paint_scroll"):
        from . import scroll_overlay_ink
        return scroll_overlay_ink.compare(case, results, compare_metrics)
    return compare_metrics(case, results)


def compare_metrics(case, results):
    line_height = None
    if "line_probe" in case:
        *results, probe = results
        x, y, w, line_height = map(float, probe.split())
        if x or y or w or not math.isfinite(line_height) or line_height <= 0:
            raise ValueError("invalid empty-line probe")
    if not case["expected"] or len(results) != len(case["indices"]) + int("probe" in case):
        raise ValueError("missing scroll metrics")
    actual, mismatches = [], []
    for i, result in enumerate(results):
        values = list(map(float, result.split()))
        signed = case.get("signed") and i < len(case["indices"])
        if (len(values) != (10 if signed else 6) or not all(map(math.isfinite, values)) or
                min(values[:6]) < 0 or any(v > 0 for v in values[6:8]) or any(v < 0 for v in values[8:])):
            raise ValueError("invalid native scroll metrics")
        actual.append([math.floor(v + .5) for v in values])
    for check in case["expected"]:
        metrics = actual[check["target"]]
        op, axis = check["operation"], check["axis"]
        expected = metrics[axis] if op == "client" else check["value"]
        if check.get("gutter"):
            if "probe" not in case:
                raise ValueError("missing calibration probe")
            expected += actual[-1][4] - actual[-1][0]
        if op == "lines":
            expected = math.floor(expected * line_height + .5)
        value = metrics[axis + {"size": 0, "offset": 4, "min": 6, "max": 8}.get(op, 2)]
        if op not in ("client", "eq", "le", "offset", "size", "min", "max", "lines"):
            raise ValueError("unknown scroll assertion")
        if value > expected or (value < expected and op != "le"):
            mismatches.append(dict(check, actual=value, expected=expected))
    return dict(status="failed" if mismatches else "passed", actual=actual, mismatches=mismatches)
