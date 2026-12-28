"""Route first-letter line metrics through native text scopes and Flex layout."""
from collections import defaultdict
import re

from grid_wpt_support.parsing_fixtures import properties
from .geometry_boxes import FLEX, native_box, available
from .geometry_dimensions import pixels
from .geometry_offsets import metrics
from .geometry_text import text_fields


def _rules(css):
    result = {}
    for selector, body in re.findall(r"([^{}]+)\{([^{}]*)}", css):
        if "::first-letter" not in selector:
            continue
        m = re.fullmatch(r"\.([\w-]+)::first-letter", selector.strip())
        props = properties(body)
        if not m or set(props) - {"line-height", "color"} or m[1] in result:
            raise ValueError("unsupported first-letter rule")
        result[m[1]] = pixels(props["line-height"])
    if not result or len(result) != css.count("::first-letter"):
        raise ValueError("unparsed first-letter selector")
    return result


def _letter(rules, node):
    matches = [rules[k] for k in node["attrs"].get("class", "").split() if k in rules]
    if len(matches) > 1:
        raise ValueError("ambiguous first-letter priority")
    return matches[0] if matches else None


def _run(fields, rules, outer, parent, subject):
    if "line_height" not in fields:
        raise ValueError("requires a definite line height")
    fields["text_first_scope"] = 1 if parent else 2
    for key, node in (("outer", outer), ("flex", parent), ("own", subject)):
        if node and (height := _letter(rules, node)) is not None:
            fields["text_letter_" + key] = height


def first_letter_cases(name, source, styles, body):
    rules = _rules(source["css"])
    nodes, children = source["nodes"], defaultdict(list)
    for i, node in enumerate(nodes):
        children[node["parent"]].append(i)
    rows = []
    for outer in children[-1]:
        if not styles[outer].get("selected"):
            continue
        wrapper = nodes[outer]
        if (wrapper["text"].strip() or styles[outer].keys() - {"line-height", "selected", "wrapper"} or
                any(k.startswith("data-") for k in wrapper["attrs"])):
            raise ValueError("unexpected first-letter wrapper")
        root, *tail = children[outer]
        css, node = styles[root], nodes[root]
        if len(tail) > 1 or css.get("display") not in FLEX:
            raise ValueError("expected a single flex child followed by an optional block")
        box = native_box(dict(node, text=""), css, styles[outer], True)
        available(box, css, styles[outer], body)
        box["children"] = []
        boxes = [box]
        checks = list(metrics(nodes, styles, root, root, 0))
        if node["text"].strip():
            if children[root]:
                raise ValueError("mixed anonymous first-letter content")
            run = text_fields(node, dict(css, display="block"))
            _run(run, rules, wrapper, node, None)
            box["children"].append(run)
        for i in children[root]:
            if children[i]:
                raise ValueError("nested text item")
            run = native_box(nodes[i], styles[i], css, False)
            _run(run, rules, wrapper, node, nodes[i])
            box["children"].append(run)
            checks.extend(metrics(nodes, styles, i, root, 0))
        counts = [len(box["children"]) + 1]
        for i in tail:
            if children[i] or styles[i].keys() - {"line-height", "font-size", "font-family"}:
                raise ValueError("expected plain text after flex")
            run = text_fields(nodes[i], styles[i])
            _run(run, rules, wrapper, None, nodes[i])
            boxes.append(dict(run, measure_text=True, available_width=800 - body["left"] - body["right"]))
            counts.append(1)
            checks.extend(metrics(nodes, styles, i, i, 1))
        if not checks or any(c["key"] != "data-expected-height" for c in checks):
            raise ValueError("unexpected first-letter assertions")
        rows.append(dict(kind="geometry", name=f"{name} L{wrapper['line']}", counts=counts,
                         boxes=boxes, expected=checks, selector=source["selector"]))
    if not rows:
        raise ValueError("no selected first-letter container")
    return rows
