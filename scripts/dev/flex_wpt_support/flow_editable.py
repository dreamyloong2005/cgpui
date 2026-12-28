"""Empty editable flex: line metrics are input, reference size is not."""
import re

from .flows_source import Panel, cascade
from .flows_rgb import build, fill
from .position_style import px
from .reference_source import local_pair


class Editable(Panel):
    editable = False

    def handle_starttag(self, tag, attrs):
        if tag == "div" and ("contenteditable", None) in attrs:
            if self.stack or self.roots or self.editable:
                raise ValueError("unexpected editable descendant")
            self.editable = True
            attrs = [a for a in attrs if a != ("contenteditable", None)]
        super().handle_starttag(tag, attrs)


def collect(path, row):
    test, ref = local_pair(path, row, row["references"][0][0], Editable)
    if not test.editable or ref.editable or test.caption != ref.caption or not test.ahem:
        raise ValueError("unmatched editable panels")
    for doc in (test, ref):
        node, = doc.roots
        if doc.scripts or doc.headings or node.get("text") or node["children"]:
            raise ValueError("expected empty panels")
        cascade(doc, 16)
    node, = test.roots
    control, = ref.roots
    s, t = node["style"], control["style"]
    if (s.get("display") != "flex" or s.get("writing-mode") not in ("vertical-rl", "vertical-lr")
            or any(s.get(k) != "0" for k in ("margin", "border", "padding", "outline"))
            or t.keys() != {"width", "height", "margin", "background"} or t["margin"] != "0"):
        raise ValueError("unmodeled editable style")
    font = re.fullmatch(r"(\d+)px/1 Ahem", s.pop("font"))
    if not font:
        raise ValueError("expected a single Ahem line")
    del s["outline"]
    data = build(test)
    data["boxes"][0]["editable_line"] = int(font[1])
    data["boxes"][0].pop("available_width")  # Orthogonal auto block size.
    expected = [[0, 0, px(t["width"]), px(t["height"]), fill(t)]]
    return dict(kind="flows", name=path.name, reference=ref.url, expected=expected, **data)
