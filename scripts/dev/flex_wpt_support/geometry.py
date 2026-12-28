"""Translate the original checkLayout selectors and every selected assertion."""
from collections import defaultdict
from pathlib import Path

from grid_wpt_support import cascade
from .geometry_atoms import atomic_runs
from .geometry_boxes import available, native_box
from .geometry_groups import groups_for
from .geometry_first_letter import first_letter_cases
from .geometry_document import attach, inline_content
from .geometry_observations import replay
from .geometry_scroll import scroll_cases, scroll_hosts
from .geometry_offsets import body_margins, compare, document_flow, metrics
from .geometry_source import FlexFixture
from .geometry_display import display_query
from .geometry_hit import hit_case
from .geometry_relations import relations
from .geometry_text import hard_breaks
from .geometry_wrappers import context, block_basis

__all__ = ["collect", "compare"]


def _rejected(name, reason):
    return dict(kind="unsupported", name=name, reason=str(reason))


def _native_tree(nodes, styles, root, end, body):
    boxes = []
    for i in range(root, end):
        parent = nodes[i]["parent"]
        if parent >= 0:
            ancestor = styles[parent]
        else:
            outer = styles[0].get("wrapper", [{}, {}])[1]
            ancestor = {k: v for k, v in outer.items() if not k.startswith("margin-")}
        box = native_box(nodes[i], styles[i], ancestor, i == root)
        attach(box, nodes[i])
        if i != root:
            boxes[parent - root].setdefault("children", []).append(box)
        elif nodes[i].get("block_host"):
            block_basis(box, styles[root], body)
            if "inline_em" in nodes[i]:
                box["inline_em"] = nodes[i]["inline_em"]
        else:
            available(box, styles[root], ancestor, body)
        boxes.append(box)
    return boxes[0]


def cases(name, source, styles):
    if "hit" in source:
        return hit_case(name, source, styles)
    nodes = [dict(n, dom_index=i) for i, n in enumerate(source["nodes"])]
    nodes, styles = context(nodes, styles, source)
    nodes, styles = inline_content(nodes, styles, source)
    if "scroll_targets" in source:
        nodes, styles = scroll_hosts(nodes, styles)
    nodes, styles = hard_breaks(*atomic_runs(nodes, styles, source.get("css", "")))
    source = dict(source, nodes=nodes)
    body = body_margins(styles)
    if "::first-letter" in source.get("css", "") and "comparisons" not in source:
        return first_letter_cases(name, source, styles, body)
    if "comparisons" in source:
        return relations(name, source, styles, body, _native_tree)
    selected = source.get("scroll_targets")
    if source.get("only_selected_height"):
        selected = [n["dom_index"] for n, st in zip(nodes, styles, strict=True) if st.get("selected")]
        if any("data-expected-height" not in nodes[i]["attrs"] for i in selected):
            raise ValueError("missing selected height attribute")
    groups, ends = groups_for(nodes, styles, selected)
    if "rect_root" in source and next(iter(groups)) != source["rect_root"]:
        raise ValueError("DOMRect subject missing from checkLayout")
    if scroll := scroll_cases(name, source, styles, body, groups, ends, _native_tree):
        return scroll
    boxes, counts, checks, display = [], [], [], []
    for number, (root, indices) in enumerate(groups.items()):
        end = ends[root]
        boxes.append(_native_tree(nodes, styles, root, end, body))
        counts.append(end - root)
        for index in indices:
            if "data-expected-display" in nodes[index]["attrs"]:
                display.append(display_query(source, styles, index))
            if source.get("only_selected_height"):
                checks.append(dict(box=number, op="assert_equals", right=int(nodes[index]["attrs"]["data-expected-height"]),
                                   left=dict(box=number, index=index-root, metric="offsetHeight")))
            else:
                checks.extend(metrics(nodes, styles, index, root, number))
    common = dict(kind="geometry", selector=source["selector"])
    if source.get("only_selected_height"):
        return [dict(**common, name=name, boxes=boxes, counts=counts, expected=checks, exact=True)]
    if any(check.get("body") for check in checks):
        if source.get("loose_text"):
            raise ValueError("loose text before document offsets")
        count = max(c["box"] for c in checks if c.get("body")) + 1
        horizontal = not any(c.get("body") and c["axis"] == 1 for c in checks)
        flow = document_flow(nodes, styles, list(groups)[:count], horizontal)
        return [dict(**common, name=name, boxes=boxes, counts=counts, body=body,
                     flow=flow, flow_count=count, expected=checks), *display]
    by_root = defaultdict(list)
    for check in checks:
        by_root[check["box"]].append({**check, "box": 0})
    lines = [nodes[root]["line"] for root in groups]
    unique = len(set(lines)) == len(lines)
    labels = [f"{name} L{line}" + ("" if unique else f" #{i + 1}") for i, line in enumerate(lines)]
    return display + [dict(**common, name=labels[i], boxes=[boxes[i]],
                           counts=[counts[i]], expected=by_root[i])
                      for i, root in enumerate(groups) if by_root[i]]


def _replay(name, sources, styles):
    rows = [cases(name, source, cascade_) for source, cascade_ in zip(sources, styles, strict=True)]
    return replay(name, sources, rows)


def collect(folder: Path, names: list[str], browser: Path | None):
    results, pending = {}, {}
    for name in names:
        path = folder / name
        html = path.read_text(encoding="utf-8", errors="replace")
        if not any(key in html for key in ("checkLayout(", ".getBoundingClientRect()", ".offsetHeight",
                                           ".offsetLeft", ".offsetWidth", ".elementFromPoint(",
                                           ".scrollWidth", ".scrollHeight")):
            continue
        try:
            if browser is None:
                raise ValueError("needs Chromium for hidden CSS cascade; use --browser")
            pending[name] = FlexFixture(path, folder).snapshots()
        except (OSError, ValueError, KeyError, IndexError, TypeError) as error:
            results[name] = [_rejected(name, error)]
    if pending:
        inputs = [row for sources in pending.values() for row in sources]
        styles = cascade.computed_styles(inputs, browser)
        if len(styles) != len(inputs):
            raise ValueError("missing CSS cascade snapshots")
        cursor = 0
        for name, sources in pending.items():
            computed = styles[cursor:cursor + len(sources)]
            cursor += len(sources)
            try:
                results[name] = _replay(name, sources, computed)
            except (ValueError, TypeError, KeyError, ZeroDivisionError, OverflowError) as error:
                results[name] = [_rejected(name, error)]
    return results
