"""Native named-line subgrid trees, matched against separate WPT reference trees."""
import math
import re

from . import backdrop, boxes, diagram, glyph_paint, grid_panels, lanes_named_panels, protocol, reference
from .lanes_named_panels import PATH
FLEX = {"display": "flex", "column-gap": "4px", "row-gap": "4px", "align-items": "flow-start"}
LANES = {"grid-lanes", "inline-grid-lanes"}


def shell(styles):
    # Retain the original wrapper for the pair check. A single flex line
    # of fixed intrinsic widths can be split only after proving it fits.
    if styles and styles[0].get("wrapper") == [{}, FLEX]:
        styles[0]["wrapper"] = [{}, {}]


class NamedTree(diagram.Diagram):
    def external_context(self, n, box):
        p = self.nodes[n]["parent"]
        if (p <= 0 or self.nodes[p]["parent"] != 0 or self.styles[0].get("position") != "relative"
                or self.styles[p].get("display") != "grid"):
            raise ValueError("unexpected named outer containing block")

    def item(self, n, indices):
        style, node = self.styles[n], self.nodes[n]
        children = self.children[n]
        if children and self.styles[children[0]].get("position") == "absolute" and "position" not in style:
            if len(children) != 1 or node["parent"] != 0 or self.styles[0].get("position") != "relative":
                raise ValueError("unexpected static position host")
            if style.get("display") == "grid":
                return super().item(n, indices) | {"static_grid_item": True}
            if "display" in style or node["text"].strip():
                raise ValueError("unexpected static block")
            if "writing-mode" in style:
                # No in-flow children: a static block has the same fixed
                # border box and block-start static anchor as an empty
                # Grid. Keep its vertical direction for that anchor.
                if (style["writing-mode"] != "vertical-rl" or "height" not in style or
                        not {"top", "bottom"} <= self.styles[children[0]].keys()):
                    raise ValueError("unresolved vertical static block")
                self.styles[n] = style | {"display": "grid"}
                return super().item(n, indices) | {"static_grid_item": True}
            indices.append(n)
            i, = children
            indices.append(i)
            leaf = self.styles[i]
            if self.children[i] or not self.nodes[i]["text"].strip():
                raise ValueError("expected one absolute label")
            label = boxes.dimensions(leaf) | glyph_paint.label(self.nodes[i]["text"], leaf)
            return boxes.dimensions(style) | dict(block_anchor=True, children=[label])
        mode = style.get("writing-mode")
        if (not self.children[n] and mode in ("vertical-lr", "vertical-rl") and
                re.fullmatch("[A-Za-z0-9]", node["text"]) and "display" not in style):
            indices.append(n)
            box = boxes.dimensions(style)
            if box.get("absolute") and "position" not in self.styles[node["parent"]]:
                self.external_context(n, box)
            parent = self.styles[node["parent"]]
            for prop, default in (("direction", "ltr"), ("writing-mode", "horizontal-tb")):
                if style.get(prop) != parent.get(prop):
                    box["declarations"] += ";" + prop + ":" + style.get(prop, default)
            text = glyph_paint.label(node["text"], {k: v for k, v in style.items() if k != "writing-mode"})
            return box | text | dict(vertical=True, vertical_rl=mode == "vertical-rl")
        return super().item(n, indices)


def _single(nodes, styles, flush, *, matrix=False):
    # Reuse the ordinary box and paint translators. Only the display
    # passed to that translator is normalized: the native parser receives
    # every actual lane template, including its named subgrid lines.
    clean = []
    for i, (node, s) in enumerate(zip(nodes, styles, strict=True)):
        if (node["tag"] not in ("div", "x", "n", "grid-lanes", "grid", "item", "subgrid", "i")
                or "image" in node or
                s.get("position") not in (None, "relative", "absolute") or
                s.keys() & {"z-index", "float", "transform", "order"}):
            raise ValueError("unsupported named lane item")
        if s.get("display") in LANES:
            if i and not matrix and not any(s.get(k, "").startswith("subgrid") for k in
                             ("grid-template-rows", "grid-template-columns")):
                raise ValueError("expected one nested shared lane axis")
            clean.append({k: v for k, v in s.items() if k not in {"fit-tolerance", "grid-lanes-direction"}})
            clean[-1]["display"] = s["display"].removesuffix("-lanes")
        else:
            clean.append(s.copy())
        if node.get("ch_size"):
            clean[-1].pop("native-width-ch", None)
    row = diagram.request(nodes, clean, 0, flush=flush, diagram_type=NamedTree)
    lanes_named_panels.labels(nodes, styles, row, flush)
    def walk(children):
        for item in children:
            yield item
            yield from walk(item.get("children", ()))
    for i, (box, s) in enumerate(zip([row, *walk(row["children"])], styles, strict=True)):
        if s.get("display") in LANES:
            css = boxes.template(s)
            for prop in ("fit-tolerance", "grid-lanes-direction"):
                if prop in s:
                    css += ";" + prop + ":" + s[prop]
            box["template" if i else "declarations"] = css
            row["context"].update(grid_profile=1, lane_tree=True)
    row["property"] = "grid-panel"
    return row


def _parts(nodes, styles, flush):
    roots = [i for i, node in enumerate(nodes) if node["parent"] == -1]
    if not roots or roots[0] or len(nodes) != len(styles):
        raise ValueError("incomplete named subgrid tree")
    for start, end in zip(roots, [*roots[1:], len(nodes)], strict=True):
        tree = backdrop._slice(nodes, start, end, 0)
        css = [style.copy() for style in styles[start:end]]
        root, head = css[0], tree[0]
        if head["tag"] == "br":
            if len(tree) != 1 or head["text"].strip() or "image" in head or root.keys() - reference.TEXT:
                raise ValueError("unexpected named diagram break")
            yield start, None, root
            continue
        if root.get("display") not in LANES | {"grid", "inline-grid"}:
            raise ValueError("unexpected named diagram container")
        margins = [boxes.px(root.pop("margin-"+side, "0px")) for side in reference.SIDES]
        inline = root["display"].startswith("inline-")
        if (any(v < 0 or not v.is_integer() for v in margins) or root.get("vertical-align") not in (None, "top")
                or not inline and (margins[1] or margins[3])):
            raise ValueError("ambiguous named lane margins")
        flow = inline, margins, root.get("vertical-align"), inline and head.get("space_before")
        yield start, _single(tree, css, flush), flow


def requests(test, styles, ref, css, name, flush, wrapper, other, reads=None):
    if wrapper != other or type(flush) is not bool:
        raise ValueError("different named lane contexts")
    if wrapper == [{}, FLEX]:
        for nodes, rules in ((test, styles), (ref, css)):
            total = -4
            for n, s in zip(nodes, rules, strict=True):
                if n["parent"] == -1:
                    if s.get("width") != "max-content":
                        raise ValueError("indefinite named flex item")
                    total += 4 + sum(boxes.px(s.get("padding-"+k, "0px")) for k in ("left", "right"))
                elif "width" in s:
                    total += boxes.px(s["width"])
            if total > 784:
                raise ValueError("shrinking named flex line")
    rows, index = [], 0
    for (start, a, flow), (_, b, match) in zip(_parts(test, styles, flush), _parts(ref, css, flush), strict=True):
        if flow != match or (a is None) != (b is None):
            raise ValueError("mismatched named panel context")
        if a is None:
            continue
        if not a["context"].get("lane_tree") or protocol.request(0, a) == protocol.request(0, b):
            raise ValueError("missing independent named lane comparisons")
        labels = glyph_paint.has_labels(a)
        if labels != glyph_paint.has_labels(b):
            raise ValueError("unpaired named labels")
        if reads is not None:
            # div > div selects one or two subgrids per frame. An unexpected
            # selector or an extra read cannot be silently dropped.
            first = index
            end = start + 1 + len(list(protocol.flatten(a["children"])))
            while index < len(reads) and reads[index]["index"] < end:
                read = reads[index]
                if (read["index"] != start+1+index-first or
                        read["property"] not in ("grid-template-rows", "grid-template-columns") or
                        read["property"] != reads[first]["property"]):
                    raise ValueError("inconsistent nested track getter")
                index += 1
            if first == index:
                raise ValueError("missing named subgrid track reads")
            a.update(property="track-frame", named_reads=reads[first:index])
            a["context"].update(read_nested=True, read_chain=True, read_rows=reads[first]["property"].endswith("rows"))
        a.update(reference=name, reference_case=b, panel_index=len(rows), label_panel=labels, named_panel=True,
                 compare_baseline=flow[0] and flow[2] is None)
        if flush and all(sum(node["parent"] == -1 for node in tree) == 1 for tree in (test, ref)):
            lanes_named_panels.solo_inline(a, wrapper, flow)
        rows.append(a)
    if not rows or index != len(reads or []):
        raise ValueError("incomplete named subgrid group")
    return rows


def compare(case, value, references):
    try:
        if not case["label_panel"]:
            if "named_reads" in case:
                raise ValueError("missing named getter label")
            return grid_panels.compare(case, value, references)
        if len(references) != 1 or references[0][0] != "ok":
            raise ValueError("missing named lane reference")
        observed = []
        if "named_reads" in case:
            frame, tracks, paint = value.split(":")
            observed = [bytes.fromhex(x).decode() for x in tracks.split("/")]
        else:
            frame, paint = value.split(" : ")
        target, ink = references[0][1].split(" : ")
        actual, match = [list(map(float, s.split())) for s in (frame, target)]
        solo = "solo_strut" in case["context"]
        if any(len(v) != (5 if solo else 3) or not all(map(math.isfinite, v)) or min(v[:2]) <= 0 or
               solo and (v[3] < 0 or v[4] < v[1]) for v in (actual, match)):
            raise ValueError("invalid named panel geometry")
        expected = [r["expected"] for r in case.get("named_reads", ())]
        result = glyph_paint.compare(case, paint, [("ok", ink)])
        # On an otherwise empty line the exported baseline affects paint
        # via the strut-derived origin and line height, not as a visible mark.
        alignment = actual[3:] != match[3:] if solo else case["compare_baseline"] and actual != match
        if paint != ink or actual[:2] != match[:2] or alignment:
            result.update(status="failed", error="different named panel paint or geometry")
        if observed != expected:
            result.update(status="failed", error="different nested track getters")
        return result | dict(observed_tracks=observed, frame=actual, expected_frame=match)
    except ValueError as error:
        return dict(status="failed", error=str(error))
