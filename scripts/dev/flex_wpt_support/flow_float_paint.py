"""Prove that a floated item still covers the negative-z failure flag."""
from .flows_source import Panel, cascade
from .geometry_text import text_fields
from .position_style import PALETTE, px
from .reference_alignment_source import geometry
from .reference_source import local_pair


class Strips(Panel):
    def handle_starttag(self, tag, attrs):
        if tag == "p" and not attrs and not self.stack and not self.section and not self.roots:
            self.section = "p"
            self.caption.append("<p>")
            return
        super().handle_starttag(tag, attrs)

    def handle_data(self, data):
        if data == "\xa0" and self.stack and not self.stack[-1].get("space"):
            self.stack[-1]["space"] = True
            return
        super().handle_data(data)


def read(path, row, ref, face, em):
    test, control = local_pair(path, row, ref, Strips, folder="reference")
    for doc in (test, control):
        if doc.headings or "".join(doc.scripts).strip():
            raise ValueError("unexpected generated strip")
        cascade(doc, em)
    host, = test.roots
    root, = control.roots
    if (test.caption != control.caption or root["style"] != {"position": "relative"} or
            host["style"].get("position") != "relative" or host["style"]["display"] != "flex" or
            len(host["children"]) != 3 or host.get("text") or root.get("text")):
        raise ValueError("different strip wrappers")
    label = text_fields(dict(text=" ", anonymous_run=True, default_family=face), {"font-size": f"{em}px"})
    parent = dict(geometry(host["style"], False), relative_container=True, available_width=test.available,
                  children=[])
    ink = [dict(fill=None, relative=True)]
    layers, x = [], 0
    for node, target in zip(host["children"], root["children"], strict=True):
        css, other = dict(node["style"]), target["style"]
        if (any(v["tag"] != "p" or v.get("text") or not v.get("space") or v["children"] for v in (node, target))
                or other.get("display") != "inline-block" or other["margin"] != "0" or
                other.keys() - {"width", "height", "background-color", "position", "display",
                                "left", "top", "z-index", "margin"} or css.get("float") not in (None, "right")):
            raise ValueError("unexpected reference line")
        z = int(css.pop("z-index", 0))
        parent["children"].append(dict(geometry(css), float_right=css.get("float") == "right", **label))
        ink.append(dict(fill=PALETTE[css["background-color"]], z=z, positioned="position" in css))
        w, h = px(other["width"]), px(other["height"])
        if other.get("position") == "absolute":
            dx, dy = px(other["left"]), px(other["top"])
        else:
            if x and target["separator"]:
                raise ValueError("unexpected inter-item space")
            dx, dy = x, 0
            x += w
        layers.append((int(other.get("z-index", 0)), [dx, dy, w, h, PALETTE[other["background-color"]]]))
    layer = dict(index=0, ink=ink, level=0, offset=[0]*4, floating=False, absolute=False)
    return dict(kind="paint", comparison="native-paint-list-rgb", boxes=[parent], layers=[layer],
                expected=[rect for _, rect in sorted(layers, key=lambda v: v[0])])
