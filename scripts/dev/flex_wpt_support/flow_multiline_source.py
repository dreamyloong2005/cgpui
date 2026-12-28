"""Read the multiline Flex panels and their float/table controls independently."""
from .flows_source import Panel, cascade
from .geometry_text import text_fields
from .position_style import PALETTE, dimensions, px
from .reference_source import local_pair

COLORS = PALETTE | {"lightgreen": 0x90EE90, "#aaa": 0xAAAAAA}


class Multiline(Panel):
    def handle_starttag(self, tag, attrs):
        if tag in ("table", "tr", "td", "p"):
            data = dict(attrs)
            span = data.pop("colspan", "1")
            if (len(dict(attrs)) != len(attrs) or span not in ("1", "2") or span != "1" and tag != "td"
                    or tag == "p" and self.stack or data.keys() - {"style"}):
                raise ValueError("unexpected table or clearing paragraph")
            super().handle_starttag("div", list(data.items()))
            self.stack[-1].update(tag=tag, span=int(span))
        else:
            super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag in ("table", "tr", "td", "p"):
            if not self.stack or self.stack[-1]["tag"] != tag:
                raise ValueError("unbalanced multiline panel")
            self.stack.pop()
            self.separator = False
        else:
            super().handle_endtag(tag)

    def handle_data(self, data):
        if self.stack and not self.section and self.stack[-1]["tag"] == "p":
            node = self.stack[-1]
            node["text"] = node.get("text", "") + data
        elif self.stack and data == "\xa0" and not self.section:
            self.stack[-1]["text"] = data
        else:
            super().handle_data(data)


def documents(path, row, em):
    (ref, _), = row["references"]
    source, control = local_pair(path, row, ref, Multiline, folder="reference")
    for doc in (source, control):
        if doc.caption or doc.scripts or doc.ahem or doc.headings:
            raise ValueError("unexpected multiline script or caption")
        cascade(doc, em)
    if control.available != source.available:
        raise ValueError("different multisize containing blocks")
    return source, control, ref


def label(text, font):
    family, em = font
    return text_fields(dict(text=text, default_family=family), {"font-size": f"{em}px"})


def source_box(node, available, font, columns):
    s = dict(node["style"])
    fill = COLORS[s.pop("background-color")]
    if s.pop("display") != "flex" or s.pop("position") != "relative":
        raise ValueError("expected relative flex container")
    if columns and s.pop("float") != "left":
        raise ValueError("expected floated column")
    s.pop("margin-bottom", None)
    box, _ = dimensions(s)
    box.update(available_width=available, flex=True, children=[])
    box["style"] += ";display:flex"
    if columns:
        box.update(float_left=True, shrink_to_fit=True)
    ink = [[fill, ""]]
    for item in node["children"]:
        style, text = dict(item["style"]), item.get("text", "")
        if (item["tag"] != "div" or item["children"] or style.pop("border", "0") != "0"
                or bool(text) == columns):
            raise ValueError("unexpected multiline item")
        ink.append([COLORS[style.pop("background-color")], text])
        child, _ = dimensions(style, child=True)
        if text:
            child.update(label(text, font))
        box["children"].append(child)
    return box, ink
