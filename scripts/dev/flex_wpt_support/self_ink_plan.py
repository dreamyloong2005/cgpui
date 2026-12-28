"""Retain separate subject and control brushes for the alignment panels."""
from .panel_colors import color
from .position_style import SIDES, px
from .reference_alignment_source import EDGES, geometry


def _box(node):
    css = node["style"]
    fields = geometry({k: v for k, v in css.items() if k in EDGES})
    result = dict(fill=color(css.get("background")), edge=-1, style=css)
    if "border" in css:
        _, kind, value = css["border"].split()
        result.update(edge=color(value), stroke=kind)
    elif "border-style" in css:
        result.update(edge=color("black"), stroke=css["border-style"])
    result["widths"] = [fields["border_" + key] for key in SIDES]
    if result["edge"] < 0 and any(result["widths"]):
        raise ValueError("border without a verified brush")
    if node.get("text"):
        result["text"] = node["text"]
    elif len(node["children"]) == 1 and node["children"][0]["tag"] in ("i", "span"):
        leaf, = node["children"]
        result["text"] = leaf["text"]
        if "vertical-align" in leaf["style"]:
            em = px(css["font"].split()[0])
            result["raise"] = {"super": em/3, "sub": -em/5}[leaf["style"]["vertical-align"]]
    return result


def _children(root):
    for child in root["children"]:
        if child["style"].get("visibility") == "hidden":
            continue
        item = _box(child)
        if "text" in item:
            yield item
        elif item["fill"] >= 0 or item["edge"] >= 0:
            raise ValueError("unmodeled wrapper decoration")
        else:
            yield from _children(child)


def _tree(root):
    yield _box(root)
    for child in root["children"]:
        yield from _tree(child)


def attach(case, test, control):
    panels, plans = [], []
    for i, outer in enumerate(test.roots):
        ref = control.roots[i]
        if case.get("stretch"):
            nested, = outer["children"]
            panels.append(list(_tree(nested)))
            plans.append([_box(ref)])
            continue
        items = [_box(outer)]
        table = False
        for child in outer["children"]:
            cell = _box(child)
            if child["style"].get("display") == "table":
                table = True
                label = cell.pop("text")
                items += [cell, dict(fill=-1, edge=-1), dict(fill=-1, edge=-1, text=label)]
            else:
                items.append(cell)
        panels.append(items)
        if case.get("stacked"):
            # Independent rows are laid out in reference order, including
            # wrap-reverse. Their explicit label identities index control frames.
            by_name = {item["text"]: item for r in control.roots for item in _children(r)}
            cells = [by_name[item["text"]] for item in items[1:]]
        else:
            cells = list(_children(ref))
        if [c["text"] for c in cells] != [item["text"] for item in items if "text" in item]:
            raise ValueError("incompatible alignment label order")
        plans.append([_box(ref), *(dict(cell, index=1+j*(3 if table else 1)) for j, cell in enumerate(cells))])
    case.update(surface={"self": panels}, self_controls=plans)
    return [case]
