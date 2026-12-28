"""Numbered CSS line-name diagrams, including subgrid CSSOM reads.

Implicit counters instantiated on the first numbered child are in scope
for following siblings, not for the children of a different frame.
"""
import math
import re

from . import boxes, diagram, glyph_paint, protocol
from .parsing_cases import case

PATH = re.compile(r"subgrid/(?:line-names-(?:00[5-9]|01[012])|(?:abs-pos|writing-directions)-00[12])\.html")
RULE = re.compile(r"(?<!\S)([in])\s*\{\s*grid-row:\s*1;\s*counter-increment:\s*\1;\s*"
                  r"(?:background:\s*pink;\s*)?\}"
                  r"\s*\1::before\s*\{\s*content:\s*counter\(\1,\s*decimal\);\s*\}")


def _prepare(nodes, styles, css):
    rule = RULE.search(css)
    if (not rule or re.search(r"counter|::?before|\\", RULE.sub("", css, count=1), re.I)
            or len(nodes) != len(styles) or not nodes):
        raise ValueError("unexpected numbered grid stylesheet")
    counter = rule[1]
    pseudo = dict(content=f"counter({counter})", display="inline", width="auto", height="auto", align="baseline")
    roots, groups, labels = [], {}, {}
    for i, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        tag, parent = node["tag"], node["parent"]
        if (node["attrs"].keys() - {"id", "class", "style"} or "image" in node or
                re.search(r"counter|\\", node["attrs"].get("style", ""), re.I) or
                style.get("font-family") != "monospace" or style.get("font-size") != "12px" or
                style.get("line-height") != "12px" or "::after" in style or "writing-mode" in style):
            raise ValueError("unexpected numbered grid context")
        if parent == -1:
            roots.append(i)
            if any(k.startswith("margin-") or k == "float" for k in style):
                raise ValueError("unexpected numbered grid positioning")
        elif not roots or not roots[-1] <= parent < i or nodes[parent]["tag"] != "div":
            raise ValueError("unexpected numbered grid tree")
        if tag == "div":
            block = (parent >= 0 and "display" not in style and "width" in style and
                     "position" not in style and styles[parent].get("position") == "relative")
            if (not block and style.get("display") != "grid" or node["text"].strip() or "::before" in style or
                    style.get("position") not in (None, "relative")):
                raise ValueError("expected a static or relative grid")
            continue
        if parent == -1 or style.get("direction") != styles[parent].get("direction"):
            raise ValueError("unexpected numbered grid item direction")
        rtl = style.pop("direction", "ltr") == "rtl"
        if tag == counter:
            if (node["text"] or style.pop("::before", None) != pseudo or node["attrs"] or
                    style.get("grid-row-start") != "1" or "position" in style):
                raise ValueError("unexpected generated number")
            groups[parent] = groups.get(parent, 0)+1
            node["text"] = str(groups[parent])
        elif tag != "x" or node["text"] != "x" or "::before" in style:
            raise ValueError("expected a single Latin probe")
        italic = style.pop("font-style", "normal")
        if italic not in ("italic", "normal"):
            raise ValueError("unexpected counter font")
        labels[i] = dict(italic=italic == "italic", rtl_word=rtl)
    if not roots or len(groups) != len(roots) or set(groups.values()) != {10}:
        raise ValueError("incomplete numbering groups")
    return roots, labels


def _panel(tree, styles, flush):
    if styles[-1].get("position") != "absolute":
        if any(s.get("display") != "grid" for n, s in zip(tree, styles) if n["tag"] == "div"):
            raise ValueError("non-grid in-flow marker frame")
        return diagram.request(tree, styles, 0, flush=flush)
    if (len(tree) != 13 or tree[-1]["parent"] != 11 or tree[-2]["parent"] != 0 or
            tree[-1]["tag"] != "x" or tree[-2]["tag"] != "div" or
            [s.get("position") for s in styles[:-1]].count("relative") != 1):
        raise ValueError("ambiguous absolute counter host")
    # Construct the sole out-of-flow leaf separately. The native parent
    # resolves its grid lines; no ancestor geometry crosses the protocol.
    leaf = styles[-1]
    probe = boxes.dimensions(leaf) | glyph_paint.label(tree[-1]["text"], leaf)
    diagram.decorate(tree[-1], leaf, probe, False)
    row = diagram.request(tree[:-1], styles[:-1], 0, flush=flush)
    item = row["children"][-1]
    if len(row["children"]) != 11 or item.get("children"):
        raise ValueError("unexpected inline content in static host")
    if "template" in item:
        item["static_grid_item"] = styles[0].get("position") == "relative"
    elif "width" in item and "height" not in item and "position" not in styles[-2]:
        item["block_anchor"] = True
    else:
        raise ValueError("unsupported static counter block")
    item["children"] = [probe]
    return row


def _sheet(source, styles, flush):
    nodes = [n.copy() for n in source["nodes"]]
    styles = [s.copy() for s in styles]
    roots, labels = _prepare(nodes, styles, source["css"])
    frames = []
    for start, end in zip(roots, [*roots[1:], len(nodes)], strict=True):
        tree = [nodes[start], *(dict(n, parent=n["parent"]-start) for n in nodes[start+1:end])]
        row = _panel(tree, styles[start:end], flush)
        frame = dict(row["context"], template=row["declarations"], children=row["children"])
        if frame.pop("em") != 12:
            raise ValueError("unexpected counter em")
        def attach(index, item):
            if index in labels:
                if not item.get("paint_label"):
                    raise ValueError("unmeasured marker")
                item.update(labels[index])
            index += 1
            for child in item.get("children", []):
                index = attach(index, child)
            return index
        if attach(start, frame) != end:
            raise ValueError("lost marker or probe")
        frames.append(frame)
    return case(nodes[0]["line"], "reftest", property="counter-frames", context=dict(em=12), children=frames)


def request(source, styles, target, match, name, flush):
    left, right = _sheet(source, styles, flush), _sheet(target, match, flush)
    if (len(left["children"]) != len(right["children"]) or
            protocol.request(0, left) == protocol.request(0, right)):
        raise ValueError("missing independent numbered grids")
    if "track_reads" in source:
        indices = [i for i, n in enumerate(source["nodes"]) if n["tag"] == "div" and n["parent"] >= 0]
        reads = source["track_reads"]
        if (not indices or indices != [r["index"] for r in reads] or
                any(r["property"] != "grid-template-columns" or "order" in styles[i] or
                    not styles[i].get("grid-template-columns", "").startswith("subgrid")
                    for i, r in zip(indices, reads, strict=True))):
            raise ValueError("unmatched numbered subgrid getters")
        left["context"]["read_columns"] = True
        left["track_reads"] = reads
    left.update(reference=name, reference_case=right)
    return left


def _read(row, payload):
    header, tracks, paint = payload.split(":")
    sizes = list(map(float, header.split()))
    if len(sizes) != 2*len(row["children"]) or any(v <= 0 or not math.isfinite(v) for v in sizes):
        raise ValueError("invalid numbered grid frames")
    resolved = [bytes.fromhex(v).decode() for v in tracks.split()]
    if resolved != [r["expected"] for r in row.get("track_reads", ())]:
        raise ValueError(f"unexpected numbered subgrid resolved values: {resolved}")
    return sizes, resolved, paint


def compare(row, value, references):
    if len(references) != 1 or references[0][0] != "ok":
        return dict(status="failed", error="missing numbered diagram match")
    try:
        sizes, read, actual = _read(row, value)
        expected, _, golden = _read(row["reference_case"], references[0][1])
    except ValueError as error:
        return dict(status="failed", error=str(error))
    result = glyph_paint.compare(row, actual, [("ok", golden)])
    result.update(frame_sizes=sizes, reference_sizes=expected, resolved_tracks=read)
    # Require equal advances and preserve the whole paint (even offscreen).
    if sizes != expected or actual != golden:
        result.update(status="failed", error="different numbered Grid geometry or paint trace")
    return result
