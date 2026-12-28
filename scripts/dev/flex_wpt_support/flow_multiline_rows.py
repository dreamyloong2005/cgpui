"""Reference table tracks and top/bottom text alignment from native line measurements."""
from .flow_multiline_source import COLORS, label, source_box
from . import line_runs_paint
from .position_style import px
from .reference_pixels import compare_ink


def _table(table, probes, font):
    rows, width = [], None
    for row in table["children"]:
        if row["tag"] != "tr" or row["style"]:
            raise ValueError("unsupported control row")
        cells, x = [], 0
        for c in row["children"]:
            css = c["style"]
            align = css.get("vertical-align", "middle")
            if (c["tag"] != "td" or css["padding"] != "0" or align not in ("top", "bottom", "middle")
                    or css.keys() - {"height", "width", "padding", "vertical-align", "background-color"}):
                raise ValueError("unsupported table cell")
            w = px(css["width"]) * c["span"]
            labels = []
            for leaf in c["children"] or ([c] if "text" in c else []):
                text = leaf["text"]
                if leaf is not c and (leaf["tag"] != "div" or leaf["children"]
                                      or leaf["style"].keys() - {"background-color"}):
                    raise ValueError("unsupported control label")
                blank = text == "\xa0"
                if not blank and not all(t.isalpha() for t in text.split("\0")):
                    raise ValueError("expected one word per line")
                # The NBSP div contributes a font strut but no ink.
                run = label("x" if blank else text, font)
                probes.append(dict(run, measure_text=True, measure_baseline=True))
                color = None if leaf is c or blank else COLORS[leaf["style"]["background-color"]]
                labels.append(dict(text=text, fill=color, probe=len(probes)-1, blank=blank))
            if c["span"] != 1 and labels:
                raise ValueError("only empty spacer cells may span")
            cells.append(dict(x=x, width=w, height=px(css.get("height", "0")), align=align,
                              fill=COLORS[css.get("background-color", "transparent")], labels=labels))
            x += w
        if width is not None and width != x:
            raise ValueError("inconsistent control table width")
        rows.append(cells)
        width = x
    return dict(rows=rows, width=width, fill=COLORS[table["style"]["background-color"]])


def build(test, control, font):
    boxes, colors, expected, probes = [], [], [], []
    for panel, table in zip(test.roots, control.roots, strict=True):
        css = table["style"]
        if (table["tag"] != "table" or css["border-spacing"] != "0" or css["border-collapse"] != "collapse"
                or panel["style"]["margin-bottom"] != css["margin-bottom"]):
            raise ValueError("different table border or spacing")
        box, ink = source_box(panel, test.available, font, False)
        boxes.append(box)
        colors.append(ink)
        expected.append(_table(table, probes, font))
    return dict(boxes=boxes+probes, colors=colors, expected=expected, comparison="multiline-table-labels",
                **line_runs_paint.tables(colors, expected))


def _layout(table, probes):
    ink, labels, y = [], [], 0
    for row in table["rows"]:
        heights = [sum(probes[label["probe"]][3] for label in c["labels"]) for c in row]
        height = max(*heights, *(c["height"] for c in row))
        for c, h in zip(row, heights, strict=True):
            x, w = c["x"], c["width"]
            offset = {"top": 0, "bottom": height-h, "middle": (height-h)/2}[c["align"]]
            if c["fill"] is not None:
                ink.append([x, y, w, height, c["fill"]])
            for label in c["labels"]:
                _, base, advance, size = probes[label["probe"]]
                if not (0 < advance <= w and 0 < base <= size):
                    raise ValueError("control needs wrapping or has invalid metrics")
                if not label["blank"]:
                    labels.append([label["text"], x, y+offset])
                if label["fill"] is not None:
                    ink.append([x, y+offset, w, size, label["fill"]])
                offset += size
        y += height
    return [[0, 0, table["width"], y, table["fill"]], *ink], sorted(labels)


def compare(case, results):
    count = len(case["colors"])
    probes = [rect for (rect,) in results[count:]]
    panels = []
    for frames, colors, table in zip(results[:count], case["colors"], case["expected"], strict=True):
        target, expected = _layout(table, probes)
        ink = [r+[rgb] for r, (rgb, _) in zip(frames, colors, strict=True)]
        labels = sorted([t, r[0], r[1]] for r, (_, t) in zip(frames, colors, strict=True) if t)
        verdict = compare_ink(dict(expected=target), ink)
        verdict.update(reference_ink=target, observed_labels=labels, reference_labels=expected)
        if len(labels) != len(expected) or any(a != b or abs(x-u) > .001 or abs(y-v) > .001
                for (a, x, y), (b, u, v) in zip(labels, expected)):
            verdict.update(status="failed", reason="different text or baseline alignment")
        panels.append(verdict)
    ok = panels and all(p["status"] == "passed" for p in panels)
    return dict(status="passed" if ok else "failed", actual=panels)
