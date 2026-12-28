"""Inert unordered/ordered list fixtures with one optional first-line rule."""
import re

from .css_records import declaration, query
from .flows_source import Panel, cascade
from .geometry_text import text_fields
from .position_source import declarations
from .position_style import px
from .reference_alignment_source import geometry
from .reference_labels import defaults
from .reference_source import Diagram, local_pair


class ListSheet(Panel):
    def handle_starttag(self, tag, attrs):
        if tag == "ol":
            Diagram.handle_starttag(self, "div", attrs)
            self.stack[-1]["tag"] = tag
            return
        super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag == "ol" and self.stack and self.stack[-1]["tag"] == tag:
            return Diagram.handle_endtag(self, "div")
        super().handle_endtag(tag)

    def resolve(self, em):
        if self.caption or self.scripts or self.headings or self.ahem:
            raise ValueError("unmodeled list content")
        root, = self.roots
        css = "\n".join(self.styles)
        pattern = r"ul:first-child::first-line\s*\{([^{}]+)\}"
        rules = re.findall(pattern, css)
        if len(rules) > 1 or rules and root["tag"] != "ul":
            raise ValueError("unmatched first-line rule")
        self.styles = [re.sub(pattern, "", css)]
        cascade(self, em)
        for node in [root, *root["children"]]:
            s = node["style"]
            if not re.fullmatch(r"#[\da-fA-F]{6}", s["background"]):
                raise ValueError("requires opaque color")
            node["fill"] = int(s.pop("background")[1:], 16)
            if "border" in s and not re.fullmatch(r"\d+px solid black", s["border"]):
                raise ValueError("requires a solid black border")
            node["edge"] = px(s.get("border", "0").split()[0])
            if node is root:
                if (root["tag"] not in ("ol", "ul") or root.get("text") or not root["children"] or
                        s.pop("list-style") != "none" or px(s.pop("padding")) or
                        s.keys() - {"border", "display", "width", "flex-wrap"}):
                    raise ValueError("unexpected list")
            elif (node["tag"] != "li" or node["children"] or not node["text"].isalpha() or
                  s.keys() - {"display", "margin", "border"} or px(s["margin"]) < 0):
                raise ValueError("unexpected list item")
        return root, dict(declarations(rules[0])) if rules else {}


def read(path, row, browser):
    ref, = [url for url, rel in row["references"] if rel == "=="]
    test, target = local_pair(path, row, ref, ListSheet)
    face, em = defaults(browser)
    root, line = test.resolve(em)
    control, other_line = target.resolve(em)
    a, b = root["style"], control["style"]
    if (other_line or b.get("display", "block") != "block" or "flex-wrap" in b or root["tag"] != "ul"):
        raise ValueError("requires block control")
    source = "display:block;" + declaration({k: v for k, v in a.items() if k in ("display", "flex-wrap")})
    if line:
        if line.keys() != {"justify-content"} or a.get("display") != "flex" or a.get("flex-wrap") != "wrap":
            raise ValueError("unexpected first-line declarations")
        css = [query(0, "computed", "justify-content", [declaration(line)], line["justify-content"]),
               query(0, "first_line", "justify-content", [source, declaration(line)], "normal")]
    else:
        css = [query(0, "invalid", "display", ["display:" + a["display"]], None),
               query(0, "cascade", "display", [source], "block")]
    box = dict(geometry(a, False), children=[])
    box["style"] = source
    if "width" not in a:
        box["available_width"] = test.available
    layers, probes, items = [dict(fill=root["fill"])], [], []
    for i, (node, goal) in enumerate(zip(root["children"], control["children"], strict=True)):
        style = goal["style"]
        if ("display" in node["style"] or style.get("display") != ("inline-block" if line else None)
                or (line and i and goal["separator"])):
            raise ValueError("unexpected item formatting or inter-item space")
        fields = text_fields(node, {"font-family": face, "font-size": f"{em}px"})
        run = dict(fields, text_label=True, run_ink=0)
        box["children"].append(dict(geometry(node["style"]), children=[run]))
        layers.extend([dict(fill=node["fill"]), dict(fill=None)])
        probes.append(dict(run, measure_text=True))
        items.append(dict(fill=goal["fill"], border=goal["edge"], margin=px(style["margin"]), text=goal["text"]))
    width = px(b["width"]) if "width" in b else target.available - 2*control["edge"]
    expected = dict(width=width, border=control["edge"], fill=control["fill"], inline=bool(line), items=items)
    return [*css, dict(kind="stack", name=path.name, mode="list", comparison="native-list-paint",
                       boxes=[box], layers=[layers], probes=probes, expected=expected, reference=ref)]
