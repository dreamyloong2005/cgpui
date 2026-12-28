"""Static named-line panels with repeated labels and positioned markers."""
import re

from . import boxes

PATH = re.compile(
    r"grid-lanes/subgrid/(?:grid-subgridded-to-grid-lanes/(?:"
    r"line-names/(?:column|row)-line-names-0(?:0[5-9]|1[0-2])|column-subgrid-writing-direction-00[123]|"
    r"(?:column|row)-subgrid-abs-pos-00[12]|track-sizing/(?:(?:column|row)-subgrid-auto-fill-00[23457]|"
    r"grid-lanes-subgrid(?:-flex|-intrinsic-sizing)?))|grid-lanes-subgridded-to-grid-lanes/(?:"
    r"line-names/row-line-names-0(?:0[5-8]|1[02])|row-subgrid-abs-pos-00[12]|"
    r"(?:row|column)/grid-lanes-subgrid-003a|row/grid-lanes-subgrid-004a))(?:-ref)?\.html")

COUNTER = re.compile(r"(?<!\S)i\s*\{\s*counter-increment:\s*i;\s*background:\s*pink;\s*\}"
                     r"\s*i::before\s*\{\s*content:\s*counter\(i,\s*decimal\);\s*\}")
CH = r"([0-9]+(?:\.[0-9]+)?)ch"


def solo_inline(row, wrapper, flow):
    """Only the body's strut and one marginless atomic inline establish this line."""
    if (not row["label_panel"] or not row["compare_baseline"] or any(flow[1])
            or "named_reads" in row or len(wrapper) != 2):
        return
    doc, body = wrapper
    if (doc.keys() - {"font-size", "font-family", "line-height", "background-color"} or
            doc.get("font-family") != "monospace" or not {"font-size", "line-height"} <= doc.keys() or
            body != doc | {"margin-"+s: "0px" for s in ("top", "bottom", "left", "right")}):
        return
    em, height = boxes.px(doc["font-size"]), boxes.px(doc["line-height"])
    if not (0 < em <= 128 and 0 < height <= 256):
        raise ValueError("invalid named inline strut")
    for panel in (row, row["reference_case"]):
        panel["context"].update(solo_strut=height, solo_em=em)


def prepare(path, fixture, styles):
    css, nodes = fixture["css"], fixture["nodes"]
    if re.search(r"/(?:row|column)-subgrid-abs-pos-", path) and "counter" in css:
        if (not COUNTER.search(css) or re.search(r"counter|before|\\", COUNTER.sub("", css, count=1), re.I)
                or any("counter" in n["attrs"].get("style", "").lower() for n in nodes)):
            raise ValueError("ambiguous generated counter")
        groups = {}
        for node, s in zip(nodes, styles, strict=True):
            if node["tag"] != "i":
                continue
            parent = node["parent"]
            before = dict(content="counter(i)", display="inline", width="auto", height="auto", align="baseline")
            if (parent < 0 or nodes[parent]["parent"] != -1 or node["attrs"] or node["text"] or
                    s.pop("::before", None) != before or s.pop("font-style", "") != "italic" or
                    s.get("font-family") != "monospace" or s.get("font-size") != "12px"):
                raise ValueError("unexpected generated marker")
            groups[parent] = groups.get(parent, 0) + 1
            node["text"] = str(groups[parent])
            node["italic_counter"] = True
        if not groups or set(groups.values()) != {10}:
            raise ValueError("incomplete counter frame")
    # In these two paired diagrams, one global item rule and one fixed
    # reference track use the same ch unit. Preserve both as authored.
    if "/grid-lanes-subgrid-003a" in path:
        axis = "width" if "/row/" in path else "height"
        track = "grid-template-" + ("columns" if axis == "width" else "rows")
        count, = re.findall(r"(?<!\S)item\s*\{[^{}]*\b" + axis + r":\s*" + CH + ";", css)
        for n, s in zip(nodes, styles, strict=True):
            if s.get("font-family") != "monospace" or re.search(r"\b" + axis + r"\s*:", n["attrs"].get("style", "")):
                raise ValueError("mixed ch fonts or overrides")
            if n["tag"] == "item":
                n["ch_size"] = (axis, float(count))
            if n["parent"] == -1 and track in s:
                authored, = re.findall(track + r":\s*([0-9.]+ch auto);", css)
                s[track] = authored


def labels(nodes, styles, row, flush):
    def tree(items):
        for item in items:
            yield item
            yield from tree(item.get("children", ()))

    for node, style, item in zip(nodes[1:], styles[1:], tree(row["children"]), strict=True):
        if node.get("italic_counter"):
            if not item.get("paint_label"):
                raise ValueError("unmeasured counter label")
            item["italic"] = True
        ch = node.get("ch_size")
        # For an inline ch width the UA reports a computed px value.
        # The native zero glyph, not the browser's, sizes the item.
        if m := re.fullmatch(r"\s*width:\s*" + CH + r"\s*;?\s*", node["attrs"].get("style", "")):
            ch = "width", float(m[1])
        if not ch:
            continue
        key, value = ch
        if (not item.get("paint_label") or key not in item or value <= 0 or
                style.keys() & {"writing-mode", "direction", "font-style", "font-weight", "box-sizing"}):
            raise ValueError("unsupported ch-sized label")
        del item[key]
        item["lane_ch_" + key] = value
        ctx = row["context"]
        if "lane_native_ch" in ctx and (item["text_em"] != ctx["em"] or
                                       item["monospace"] != ctx["ch_mono"]):
            raise ValueError("different ch font in a panel")
        ctx.update(lane_native_ch=True, em=item["text_em"], ch_mono=item["monospace"])
    # Overflow from RTL borders is visible to the left of the local
    # border origin. Restore the body's inline inset on both block trees.
    if not flush and not styles[0]["display"].startswith("inline-") and row["context"].get("width", 800) < 784:
        row["panel_offset"] = {"shift_x": 8}
