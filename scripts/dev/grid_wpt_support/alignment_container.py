"""Paired inline-grid/inline-flex lines, including a row and a scrolled label."""
from hashlib import sha256
import re

from . import boxes, cascade, diagram, glyph_paint, protocol, reference
from .lanes_baseline_lines import rect
from .layout_scroll_frames import CLASSIC
from .parsing_cases import case
from .reftest_header import DiagramFixture, stylesheet

NAME = "alignment/grid-baseline-001.html"
REF = "alignment/references/grid-baseline-001-ref.html"
DIGESTS = {NAME: "2a9857c26d1c01cca729f732300291d8d729c9e64b45f4159e2fc7dd71392627",
           REF: "ce9d42e9c910bf8f852b6d64b97eb97ecf92b5f67a44aae9af9ec143b9c31d41"}


class Lines(DiagramFixture):
    tags = {"div", "br", "table", "tr", "td", "h2"}

    def __init__(self, grid, path):
        if sha256((grid/path).read_bytes()).hexdigest() != DIGESTS.get(path):
            raise ValueError("unreviewed container baseline program")
        super().__init__(grid/path, grid)
        self.flex = path == REF
        self.box_id = ("flexbox" if self.flex else "grid") + "-with-scrollbar"
        self.item_id = ("flex" if self.flex else "grid") + "item-with-scrollbar"
        if (self.stack or self.special or self.loose_text or self.scripts != [
                f'\ndocument.getElementById("{self.item_id}").scrollTop = 999;\n'
                f'document.getElementById("{self.box_id}").style.width = "auto";\n']):
            raise ValueError("unknown baseline scroll script")

    def handle_endtag(self, tag):
        # An omitted </tr> is implied by the closing table tag.
        if tag == "table" and self.stack and self.nodes[self.stack[-1]]["tag"] == "tr":
            super().handle_endtag("tr")
        super().handle_endtag(tag)

    def fixture(self):
        return dict(selector="*", nodes=self.nodes, css=stylesheet(self.css), check_wrapper=True)

    def panels(self, css):
        if css[0].pop("wrapper") != [{}, {"margin-"+s: "0px" for s in reference.SIDES}]:
            raise ValueError("unexpected document margins")
        styles = [{k: v for k, v in s.items() if k != "selected"} for s in css]
        roots = [i for i, n in enumerate(self.nodes) if n["parent"] == -1]
        right = roots.pop()
        outer = styles[right]
        if len(roots) != 9 or outer != {"position": "absolute", "width": "360px", "left": "400px", "top": "0px"}:
            raise ValueError("expected two groups of independent lines")
        for panels, limit, width in ((roots, right, 800),
                                     ([i for i, n in enumerate(self.nodes) if n["parent"] == right],
                                      len(self.nodes), boxes.px(outer["width"]))):
            for start, end in zip(panels, [*panels[1:], limit], strict=True):
                if self.nodes[start]["tag"] == "table":
                    frame, labels, host = _table(self.nodes, styles, start)
                else:
                    frame, labels, host = _inline(self.nodes, styles, start)
                root = styles[host]
                display = "flex" if self.flex else "grid"
                if root.get("display") != (display if frame.get("row_height") or frame.get("last_line")
                                           else "inline-"+display):
                    raise ValueError("wrong baseline formatting context")
                frame.update(rect(root), available_width=width, siblings=len(labels), flex_reference=self.flex,
                             outer_top=boxes.px(root["margin-top"]), outer_bottom=boxes.px(root.get("margin-bottom", "0px")),
                             column=root.get("flex-direction") == "column")
                if self.nodes[host]["attrs"].get("id") == self.box_id:
                    frame.update(initial_width=frame.pop("width"), scroll_top=999)
                items = self.items(styles, host, end)
                css_text = boxes.declarations(root, boxes.GRID | {"flex-direction"})
                yield case(self.nodes[start]["line"], "reftest", css_text, "alignment-container",
                           context=frame, children=labels+items)

    def items(self, styles, host, end):
        items = []
        if self.nodes[host]["text"].strip():
            if host+1 != end:
                raise ValueError("mixed anonymous Grid items")
            items.append(glyph_paint.label(self.nodes[host]["text"], {}))
        for i in range(host+1, end):
            node, s = self.nodes[i], dict(styles[i])
            if node["tag"] == "br":
                if self.nodes[node["parent"]]["attrs"].get("id") != self.item_id:
                    raise ValueError("unexpected baseline break")
                continue
            if node["parent"] != host:
                raise ValueError("nested baseline item")
            run = {}
            if node["attrs"].get("id") == self.item_id:
                if (s.pop("overflow-y") != "scroll" or s.pop("overflow-x") != "auto"
                        or self.nodes[host]["attrs"].get("id") != self.box_id):
                    raise ValueError("missing scrolling item")
                run = _scroll(node["text"])
            elif node["text"].strip():
                run = glyph_paint.label(node["text"], {k: v for k, v in s.items() if k != "font-weight"})
                run["label_bold"] = s.get("font-weight") == "700"
            item = rect(s, False) | run
            item["declarations"] = ";".join(filter(None, [item["declarations"], boxes.declarations(s, {"writing-mode"})]))
            if self.flex:
                item.update(auto_top=s.get("margin-top") == "auto",
                            declarations=boxes.declarations(s, {"align-self"}))
            items.append(item)
        return items


def _scroll(text):
    parts = [" ".join(line.split()) for line in text.split("\0")]
    if len(parts) != 3 or not all(re.fullmatch("[A-Za-z;'. -]+", line) for line in parts):
        raise ValueError("expected exactly three scrolled text lines")
    run = " ".join(parts)
    first = len(parts[0].split())
    return dict(paint_label=True, text_em=16, visible_words=len(run.split()), break_one=first,
                break_two=first+len(parts[1].split()), scrollable_x=True, scrollable_y=True,
                bar_width=CLASSIC["gutter_width"], **{f"text_char_{i}": ord(c) for i, c in enumerate(run)})


def _inline(nodes, styles, start):
    node, host = nodes[start], start+1
    pos, = node["offsets"]
    left, right = node["text"][:pos], node["text"][pos:]
    frame = {}
    labels = [glyph_paint.label(left, {})]
    if styles[start] or not left[-1:].isspace() or not right[:1].isspace():
        raise ValueError("unexpected line decorations or spacing")
    if styles[host] == {"display": "inline-block"}:
        # One line inside the inline-block shares its baseline with the
        # surrounding text. A sole block child exports its last baseline.
        wrapper = nodes[host]
        if wrapper["text"].strip():
            labels.append(glyph_paint.label(wrapper["text"], {}))
        else:
            frame["last_line"] = True
        host += 1
    labels.append(glyph_paint.label(right, {}))
    return frame, labels, host


def _table(nodes, styles, start):
    table, row = styles[start:start+2]
    # HTML UA sheet uses 2px separated borders. Verify every cell's
    # padding and pass its authored vertical alignment independently.
    labels = []
    padding = styles[start+2]["padding-left"]
    for i in range(start+2, start+6):
        s = styles[i]
        if s.get("display") != "table-cell" or any(s.get("padding-"+k) != padding for k in reference.SIDES):
            raise ValueError("unexpected table cell decoration")
        align = s.get("vertical-align", "baseline")
        if i < start+5:
            labels.append(glyph_paint.label(nodes[i]["text"], {}) |
                          dict(cell_top=align == "top", cell_bottom=align == "bottom"))
        elif align != "baseline":
            raise ValueError("expected a baseline-aligned grid cell")
    frame = dict(table_top=boxes.px(table["margin-top"]), row_height=boxes.px(row["height"]),
                 spacing=2, cell_padding=boxes.px(padding))
    diagram.put_color(frame, "table", reference.color(table["background-color"]))
    return frame, labels, start+6


def requests(grid, ref, browser):
    if ref != REF:
        raise ValueError("wrong flex container match")
    src, other = Lines(grid, NAME), Lines(grid, ref)
    css, control = cascade.computed_styles([src.fixture(), other.fixture()], browser)
    rows = []
    for row, target in zip(src.panels(css), other.panels(control), strict=True):
        if protocol.request(0, row) == protocol.request(0, target):
            raise ValueError("identical container queries")
        row.update(reference_case=target, reference=ref, panel_index=len(rows))
        rows.append(row)
    if len(rows) != 15:
        raise ValueError("missing container baseline panels")
    return rows
