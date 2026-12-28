"""Reverse traversal with fixed vertical glyphs, RTL words and positioned children."""
import re

from . import boxes, diagram, glyph_paint, lanes_reverse_strips
from .reftest_header import caption

PATH = re.compile(r"grid-lanes/tentative/item-placement/(?:(?:row|column)-(?:"
                  r"fill-reverse-(?:orthogonal-container-00[12]|(?:out-of-flow|track-reverse)-(?:in)?definite-size-001)"
                  r"|reverse-(?:003|dense-packing-001))|column-reverse-dense-packing-multi-span-006)\.html")
DRAFT = {"fit-tolerance", "grid-lanes-direction", "grid-lanes-pack"}


class Reverse(diagram.Diagram):
    def item(self, n, indices):
        style, node = self.styles[n], self.nodes[n]
        if style.get("writing-mode") == "vertical-rl" and node["text"].strip():
            if (self.children[n] or node["tag"] != "item" or not re.fullmatch("[0-9]", node["text"]) or
                    style.pop("font-family", None) != "sans-serif" or style.pop("text-align", None) != "center" or
                    style.get("line-height") != "16px" or "height" not in style or "width" not in style):
                raise ValueError("expected one centered vertical sans-serif digit")
            indices.append(n)
            font = {k: v for k, v in style.items() if k != "writing-mode"}
            box = boxes.dimensions(style) | glyph_paint.label(node["text"], font)
            box["declarations"] += ";writing-mode:vertical-rl"
            return box | dict(center_digit=True, sans_serif=True, vertical=True, vertical_rl=True)
        if style.get("direction") == "rtl":
            text = node["text"]
            if self.children[n] or not re.fullmatch("[a-zA-Z]+(?: [a-zA-Z]+)*", text):
                raise ValueError("expected a plain Latin run inside the RTL paragraph")
            indices.append(n)
            # These words keep LTR glyph order, right aligned per line.
            font = {k: v for k, v in style.items() if k != "direction"}
            return boxes.dimensions(style) | glyph_paint.label(text, font) | dict(rtl_lines=True)
        if "overflow-x" in style:
            if (style["overflow-x"] != "hidden" or style.get("overflow-y") != "hidden" or
                    self.children[n] or node["text"] or not {"width", "height"} <= style.keys()):
                raise ValueError("unexpected clipped reference leaf")
            box = boxes.dimensions(style)
            del style["overflow-x"], style["overflow-y"]
            indices.append(n)
            return box
        return super().item(n, indices)


def _native(nodes, styles):
    s = styles[1]
    if s.get("display") != "grid-lanes" or any(n["parent"] != 1 for n in nodes[2:]):
        raise ValueError("expected one labelled lane container")
    clean = [dict(s) for s in styles]
    clean[1] = {k: v for k, v in s.items() if k not in DRAFT}
    clean[1]["display"] = "grid"
    row = diagram.request(nodes, clean, 1, diagram_type=Reverse)
    row["context"].update(grid_profile=1, lane_tree=True)
    row["declarations"] = boxes.template(s)+";"+boxes.declarations(s, DRAFT)
    return row


def requests(nodes, styles, ref, css, name, flush):
    head, i = caption(nodes, styles)
    if (flush or i != 1 or caption(ref, css) != (head, i) or not head or
            not styles[i].get("grid-lanes-direction", "").endswith("reverse")):
        raise ValueError("unexpected reverse placement pair")
    row = _native(nodes, styles)
    if css[i].get("display") == "grid-lanes":
        target = _native(ref, css)
    else:
        clean = [dict(s) for s in css]
        lanes_reverse_strips.lower(ref, clean)
        target = diagram.request(ref, clean, 1, diagram_type=Reverse)
    # In the dense diagrams the final block has neither a background
    # nor a border, clip, or following content. Its flow height is not
    # observable: translated siblings keep their original slots. Compare
    # the complete native glyph and fill raster at the common page origin.
    if styles[i].get("grid-lanes-pack") == "dense":
        if any(s.keys() - boxes.GRID - DRAFT - {"selected"} for s in (styles[i], css[i])):
            raise ValueError("unexpected painted or constrained dense root")
        return [row | dict(reference=name, reference_case=target)]
    # Negative margins may place a later box in front of an earlier
    # label. The match can supply just the visible portion; compare the
    # actual composition including native glyph coverage, not raw quads.
    signed = any(k.startswith("margin-") and v.startswith("-") for s in styles[2:] for k, v in s.items())
    target.update(property="lane-frame")
    return [row | dict(property="lane-frame", reference=name, reference_case=target,
                       alignment_frame=True, exact_label_frame=not signed)]
