"""Read the pinned CSS Break host, overlays and Grid item tree."""
from html.parser import HTMLParser
from typing import NamedTuple

from .break_tracks import geometry, pixels
from .harness_sources import declarations


class Panel(NamedTuple):
    columns: int
    lines: list
    masks: list
    fragments: list


class Boxes(HTMLParser):
    def __init__(self, source):
        super().__init__()
        self.stack, self.matches = [[]], []
        self.feed(source)
        self.close()

    def handle_starttag(self, tag, attrs):
        props = dict(attrs)
        if tag == "link" and props.get("rel") == "match":
            self.matches.append(props["href"])
        if tag == "div":
            children = []
            self.stack[-1].append((declarations(props.get("style", "")), children))
            self.stack.append(children)

    def handle_endtag(self, tag):
        if tag == "div":
            self.stack.pop()


def corner(style, start, end, size):
    edges = (style.get(start), style.get(end))
    if not 0 < size <= 100 or edges not in (("0", None), (None, "0")):
        raise ValueError("unexpected overlay bounds")
    return 0 if edges[0] == "0" else 100 - size


def mask(style, children):
    if children or style.get("position") != "absolute" or style.get("background") != "green":
        raise ValueError("unexpected overlay")
    w, h = pixels(style["width"]), pixels(style["height"])
    return [corner(style, "left", "right", w), corner(style, "top", "bottom", h), w, h]


def frame(source):
    boxes = Boxes(source)
    [hosts] = boxes.stack
    [(style, contents)] = hosts
    (grid, items), *overlays = contents
    # The panels without column-fill use the initial balance value. Their
    # 200px block extent already fills both 100px fragmentainers.
    if (boxes.matches != ["../../reference/ref-filled-green-100px-square.xht"] or
            style["background"] != "red" or style["column-gap"] != "0" or
            style.get("column-fill", "balance") not in ("auto", "balance") or
            style["columns"] not in ("2", "4") or grid["display"] != "grid" or
            style["height"] != "100px" or style["width"] != "100px" or
            not items or any(item["background"] != "green" for item, _ in items)):
        raise ValueError("unexpected multicolumn panel")
    columns = int(style["columns"])
    lines, fragments = geometry(grid, items, 100 // columns)
    return Panel(columns, lines, [mask(*item) for item in overlays], fragments)
