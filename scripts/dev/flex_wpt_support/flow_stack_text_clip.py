"""Text-overflow does not ellipsize a Flex formatting context (CSS Overflow §5.2)."""
from math import isfinite

from .css_records import declaration, query
from .flow_stack_source import Sheet
from .geometry_text import text_fields
from .position_style import px
from .reference_labels import defaults
from .reference_source import Diagram, local_pair


class TextSheet(Sheet):
    def handle_starttag(self, tag, attrs):
        if tag == "b" and len(self.stack) == 1 and not attrs:
            Diagram.handle_starttag(self, "div", attrs)
            self.stack[-1]["tag"] = "b"
            return
        super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag == "b" and self.stack and self.stack[-1]["tag"] == "b":
            return Diagram.handle_endtag(self, "div")
        super().handle_endtag(tag)

    def handle_data(self, data):
        if len(self.stack) == 1 and data.strip():
            self.stack[-1]["children"].append(dict(tag="#text", text=data.strip(), attrs={}, children=[]))
            return
        super().handle_data(data)


def _items(node):
    for item in node["children"]:
        word = item["text"]
        if (item["tag"] not in ("#text", "b", "div") or item["children"] or item["style"] or
                not word.isascii() or not word.isalpha()):
            raise ValueError("requires plain unbreakable items")
        yield item["tag"], word


def read(path, row, ref, browser):
    test, control = local_pair(path, row, ref, TextSheet, folder="reference")
    face, em = defaults(browser)
    for doc in (test, control):
        doc.resolve()
        if doc.caption or doc.font:
            raise ValueError("unexpected caption or font override")
    boxes, layers, probes, expected = [], [], [], []
    for root, other in zip(test.roots, control.roots, strict=True):
        a, b = dict(root["style"]), dict(other["style"])
        width, target = px(a.pop("width")), px(b.pop("width"))
        if (a.pop("overflow") != "hidden" or b != {"display": "flex", "overflow": "hidden"} or
                a != {"display": "flex", "text-overflow": "ellipsis"} or not other["children"]):
            raise ValueError("requires a clipped Flex container with an unellipsized control")
        box = dict(style=declaration(a), width=width, clip_overflow=True, run_ink=0, children=[])
        items = []
        for (tag, text), (kind, word) in zip(_items(root), _items(other), strict=True):
            if tag != kind:
                raise ValueError("text item kinds differ")
            font = {"font-family": face, "font-size": f"{em}px", "font-weight": "700" if tag == "b" else "400"}
            fields = text_fields(dict(text=text), font)
            box["children"].append(dict(fields, **{"text_anonymous" if tag == "#text" else "text_label": True}))
            items.append(dict(text=word, weight=700 if kind == "b" else 400, probe=len(probes)))
            probes.append(dict(fields, text_label=True, measure_text=True))
        boxes.append(box)
        layers.append([dict(fill=None) for _ in range(1 + len(items))])
        expected.append(dict(width=target, items=items))
    # Use strict CSSOM as well as the normal, recovering stylesheet parser.
    css = query(0, "computed", "text-overflow", [boxes[0]["style"]], test.roots[0]["style"]["text-overflow"])
    return dict(kind="stack", mode="clip", comparison="native-clipped-text", boxes=boxes,
                layers=layers, probes=probes, css=css["request"], computed=css["expected"], expected=expected)


def compare(case, panels, answers):
    sizes = []
    for answer in answers[:-1]:
        x, y, w, h = map(float, answer.split())
        if x or y or not all(isfinite(v) and v > 0 for v in (w, h)):
            raise ValueError("invalid standalone label")
        sizes.append((w, h))
    ok = answers[-1] == case["computed"]
    goal = []
    for (size, painted), plan in zip(panels, case["expected"], strict=True):
        width, items = plan["width"], plan["items"]
        height = max(sizes[i["probe"]][1] for i in items)
        x, commands = 0, []
        for item in items:
            w = sizes[item["probe"]][0]
            commands.append([item["text"], x, 0, w, height, 0, 0, 0, width, height, item["weight"]])
            x += w
        goal.append(([width, height], commands))
        ok &= x > width and size[0] == width and abs(size[1] - height) <= .001 and len(painted) == len(commands)
        for a, b in zip(painted, commands):
            ok &= a[0] == b[0] and all(abs(u-v) <= .001 for u, v in zip(a[1:], b[1:], strict=True))
    return dict(status="passed" if ok else "failed", actual=panels, computed_value=answers[-1], control=goal)
