"""One-line flex hosts for Grid Lanes stacking baselines and independent matches."""
import re

from . import boxes, reference
from .lanes_baseline_lines import VISUAL, TEXT, grid, line, rect
from .parsing_cases import case

GAPS = {"row-gap", "column-gap"}


def _gap(s):
    if s.get("column-gap") != s.get("row-gap"):
        raise ValueError("asymmetric baseline reference gap")
    return boxes.px(s.get("column-gap", "0px"))


def _avoid(css, nodes):
    # Computed column count and width come from the cascade. Admit only
    # one direct break-inside rule applying to every unfragmentable item.
    rules = re.findall(r"\.([-\w]+)\s*\{[^{}]*\bbreak-inside\s*:\s*avoid\s*;[^{}]*\}", css)
    if (len(rules) != 1 or len(re.findall(r"\bbreak-(?:before|inside|after)\s*:", css)) != 1
            or any(rules[0] not in n["attrs"].get("class", "").split() for n in nodes)):
        raise ValueError("missing unfragmentable column items")


def _reference(doc, styles, i, end, under, positioned):
    nodes, s = doc["nodes"], styles[i]
    if (s.keys() - VISUAL - GAPS - {"position", "column-count", "column-width", "align-items",
                                     "margin-left", "margin-top"} or nodes[i]["text"].strip(reference.SPACE)
            or any(n["tag"] != "div" for n in nodes[i:end])):
        raise ValueError("unexpected column reference")
    frame = rect(s)
    items = []
    if s.get("display") == "flex" and not positioned:
        columns = [j for j in range(i+1, end) if nodes[j]["parent"] == i]
        if (s.get("align-items") != "flow-start" or len(columns) != 2 or columns[0] != i+1
                or s.keys() - VISUAL - GAPS - {"align-items"} or s.keys() & {"width", "height"}):
            raise ValueError("unexpected reference track list")
        frame.update(columns=len(columns), gap=_gap(s), tracks=True)
        for k, j in enumerate(columns):
            t = styles[j]
            stop = columns[k+1] if k+1 < len(columns) else end
            if (t.keys() - TEXT - GAPS - {"width", "height", "flex-direction", "align-self"} or
                    t.get("display") != "flex" or t.get("flex-direction") != "column"
                    or _gap(t) != frame["gap"] or nodes[j]["text"].strip(reference.SPACE) or j+1 == stop):
                raise ValueError("unsupported explicit baseline track")
            width = boxes.px(t.get("width", "0px"))
            if frame.setdefault("column_width", width) != width:
                raise ValueError("unequal flex track widths")
            for a in range(j+1, stop):
                if nodes[a]["parent"] != j:
                    raise ValueError("unexpected reference track nesting")
                item = line(nodes[a], styles[a], t, under)
                items.append(item | dict(column=k, column_height=boxes.px(t.get("height", "0px")),
                                         export_first=a == j+1 and t.get("align-self") == "baseline",
                                         export_last=a == stop-1 and t.get("align-self") == "last baseline"))
        if sum(t["export_first"] + t["export_last"] for t in items) != 1:
            raise ValueError("expected exactly one aligned reference track")
    else:
        column = "column-count" in s
        if any(n["parent"] != i for n in nodes[i+1:end]) or s.get("display"):
            raise ValueError("unexpected reference structure")
        if column:
            if positioned or s.keys() - VISUAL - {"column-count", "column-gap", "column-width"} or (
                    s.keys() & {"width", "height"}):
                raise ValueError("unexpected multicolumn baseline style")
            _avoid(doc["css"], nodes[i+1:end])
            frame.update(columns=int(s["column-count"]), column_width=boxes.px(s.get("column-width", "")),
                         gap=boxes.px(s.get("column-gap", "")))
        elif ((not positioned and i+1 != end) or not {"width", "height"} <= frame.keys()
              or s.get("position") != ("relative" if positioned else None)
              or s.keys() - VISUAL - {"position", "margin-left", "margin-top"}):
            raise ValueError("expected fixed positioned or empty reference")
        else:
            frame.update(fixed_host=True, ml=boxes.px(s.get("margin-left", "0px")),
                         mt=boxes.px(s.get("margin-top", "0px")))
        items = [line(nodes[j], styles[j], s, under, absolute=positioned, column=column)
                 for j in range(i+1, end)]
    return frame | dict(template="", children=items)


def request(doc, styles, i, end, lanes):
    nodes, root = doc["nodes"], styles[i]
    positioned = root.get("position") == "relative" and not lanes
    parts = [j for j in range(i+1, end) if nodes[j]["parent"] == i]
    if (len(parts) not in (2, 3) or parts[:2] != [i+1, i+2] or len(parts) == 3 and parts[-1] != end-1
            or root.get("display") != "flex" or root.keys() - VISUAL - GAPS - {"align-items", "position"}
            or "position" in root and not positioned
            or root.get("align-items") not in ((None,) if positioned else ("baseline", "last baseline"))
            or nodes[i]["text"].strip(reference.SPACE) or "width" not in root or "height" in root):
        raise ValueError("expected an unwrapped baseline flex line")
    under = root.get("text-decoration-line") == "underline"
    context = rect(root) | dict(flex_host=True, grid_profile=1, gap=_gap(root), positioned=positioned,
                                last=root.get("align-items") == "last baseline")
    j, stop = parts[1], parts[2] if len(parts) == 3 else end
    if lanes or styles[j].get("display") == "grid":
        center = grid(nodes, styles, j, stop, under, lanes)
    else:
        center = _reference(doc, styles, j, stop, under, positioned)
    children = [line(nodes[i+1], styles[i+1], root, under, absolute=positioned), center]
    if len(parts) == 3:
        children.append(line(nodes[stop], styles[stop], root, under))
    return case(nodes[i]["line"], "reftest", center["template"], "lane-baseline",
                context=context, children=children)
