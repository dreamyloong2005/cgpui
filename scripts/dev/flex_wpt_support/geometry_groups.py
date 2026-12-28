"""Translate checkLayout or CSSOM scroll selection to native layout roots."""
from collections import defaultdict
from .geometry_boxes import FLEX


def groups_for(nodes, styles, targets_by_dom=None):
    if len(nodes) != len(styles):
        raise ValueError("missing CSS declarations")
    roots, ends, selected, observed = [], [], set(), set()
    for index, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        parent = node["parent"]
        root = roots[parent] if parent >= 0 else None
        if root is None and (style.get("display") in FLEX or node.get("block_host") or node.get("grid_root")):
            root = index
        roots.append(root)
        ends.append(index + 1)
        if root is not None:
            ends[root] = index + 1
        # check-layout-th checks the selected node's subtree AND its parent.
        if style.get("selected"):
            if parent >= 0:
                observed.add(parent)
            selected.add(index)
        if parent in selected:
            selected.add(index)
    observed.update(selected)
    targets = defaultdict(list)
    for i in sorted(observed):
        if targets_by_dom is None:
            match = any(k.startswith("data-") and not k.startswith("data-test") for k in nodes[i]["attrs"])
        else:
            match = nodes[i].get("dom_index") in targets_by_dom
        if match:
            if roots[i] is None:
                raise ValueError("assertion outside flex layout")
            targets[roots[i]].append(i)
    if targets_by_dom is not None and sum(map(len, targets.values())) != len(targets_by_dom):
        raise ValueError("missing scroll target")
    if not targets:
        raise ValueError("no metrics for the selected nodes")
    return targets, ends
