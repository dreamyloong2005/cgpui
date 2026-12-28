"""Supplemental CSS Break Grid first-baseline alignment. Outside the css-grid gate."""
from typing import NamedTuple

import grid_break_wpt as common
from grid_wpt_support.break_panels import Boxes, Panel, mask
from grid_wpt_support.break_tracks import pixels, project
from grid_wpt_support.harness_sources import declarations

PIN = {8: "33d354a94c634bad09db9ee39a3eead7d0a1103c5ac32a4e3b91466dc5ebaaeb"}


class Inlines(Boxes):
    # Only the empty inline-blocks in the source supply baselines. There
    # are no characters, borders or padding contributing to these lines.
    in_span = False

    def handle_starttag(self, tag, attrs):
        if self.in_span:
            raise ValueError("expected an empty span")
        if tag == "span":
            style = declarations(dict(attrs)["style"])
            if style.keys() != {"display", "height"} or style["display"] != "inline-block":
                raise ValueError("expected an unsized inline-block width")
            self.stack[-1].append(pixels(style["height"]))
            self.in_span = True
        else:
            super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if self.in_span != (tag == "span"):
            raise ValueError("invalid span nesting")
        self.in_span = False
        super().handle_endtag(tag)

    def handle_data(self, data):
        if (self.in_span and data) or (len(self.stack) > 2 and data.strip()):
            raise ValueError("expected an empty span")


class Case(NamedTuple):
    panel: Panel
    geometry: dict
    clips: list


def frame(source):
    boxes = Inlines(source)
    [[(host, [(grid, peers), overlay])]] = boxes.stack
    if (boxes.matches != ["../../reference/ref-filled-green-100px-square.xht"] or
            host != {"position": "relative", "width": "100px", "height": "100px", "columns": "2",
                     "column-gap": "0", "background": "red"} or
            grid != {"display": "grid", "grid-template-columns": "auto auto",
                     "line-height": "0", "align-items": "baseline"} or len(peers) != 2):
        raise ValueError("unexpected baseline panel")
    columns = int(host["columns"])
    width = pixels(host["width"]) // columns
    unit = width // len(peers)
    heights, lines = [], []
    for style, children in peers:
        if (style.keys() != {"background", "height"} or style["background"] != "green" or
                len(children) != 1 or type(children[0]) is not int):
            raise ValueError("expected one inline-block per green item")
        heights.append(pixels(style["height"]))
        lines.append(children[0])
    # The baseline of an empty inline-block is its margin-box bottom,
    # not the bottom of the surrounding green Grid item.
    baseline = max(lines)
    row = baseline + max(h - line for h, line in zip(heights, lines))
    items, spans, tracks, clips, rects = [], [], [], [], []
    for i, (h, line) in enumerate(zip(heights, lines)):
        x, y = i * unit, baseline - line
        tracks.append([x, unit])
        items.append([x, y, unit, h])
        spans.append([x, y, 0, line])
        for rect in project(x, unit, y, h):
            clips.append([i, x, y, unit, rect[4], rect[0], rect[2]])
            rects.append(rect)
            y += rect[4]
    expected = dict(baseline=baseline, box=[0, 0, width, row], rows=[[0, row]], tracks=tracks,
                    extent=row, overflow=row, items=items, spans=spans)
    return Case(Panel(columns, [], [mask(*overlay)], rects), expected, clips)


def numeric(value):
    if isinstance(value, list):
        return all(map(numeric, value))
    return type(value) in (float, int)


def compare(case, row):
    missing = common.compare(case.panel, row)
    if missing:
        return missing
    for name, expected in case.geometry.items():
        if row.get(name) != expected or not numeric(row[name]):
            raise ValueError(f"expected {name} {expected}")
    clips = row.get("clips")
    if (not isinstance(clips, list) or len(clips) != len(row["rects"]) or not all(
            isinstance(c, list) and len(c) == 7 and all(type(v) in (float, int) for v in c) for c in clips) or
            sorted(zip(clips, row["rects"])) != sorted(zip(case.clips, case.panel.fragments))):
        raise ValueError(f"expected source and destination clips {case.clips}")
    return 0


def panels(root, fixtures):
    common.check_reference(root)
    return {n: frame(common.source(f"css/css-break/grid/grid-item-fragmentation-{n:03}.html",
                                   digest, root, fixtures)) for n, digest in PIN.items()}


def native():
    return common.native("grid_baseline_break_wpt_test", "CGPUI_GRID_BASELINE_BREAK_RESULT")


def main():
    return common.run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
