"""Audited, legend-free HTML fieldsets. Never lower the fieldset to a div."""
from hashlib import sha256
import re

from . import boxes, formatting_context
from .fixtures import Fixture
from .harness_sources import declarations
from .parsing_cases import case

FIRST = "fieldset-first-line-crash.html"
LANES = "grid-lanes/grid-lanes-fieldset-crash.html"
CONTROL = "subgrid/independent-formatting-context-fieldset.html"
DIGESTS = {
    FIRST: "a7556e3a7a9377fe3b158755c966ffeecc87dddec7a4022d0553409e9faa86b7",
    LANES: "4388656c558b8380d9f87815062105d9dfbf4273654cd37ba8aea370cdd2dba0",
    CONTROL: "ea1569d7be5a8225b862c759e6bd89c8352ec544527f196d7b02ba6d401c5281",
    CONTROL.replace(".html", "-ref.html"): "bba9666c8a42cfaf20d6ba0d51f945b7344287fe9408086b4edfd03caf119980",
}
RULE = re.compile(r"([^{}]+)\{([^{}]*)\}")


class Document(Fixture):
    tags = {"fieldset", "div", "button", "p"}

    def __init__(self, grid, path, digests):
        if sha256((grid / path).read_bytes()).hexdigest() != digests.get(path):
            raise ValueError("unreviewed control fixture")
        super().__init__(grid / path, grid)
        # HTML closes the single open fieldset implicitly at EOF.
        if path == FIRST and self.stack == [0]:
            self.handle_endtag("fieldset")
        if self.executable or self.stack or self.special or self.loose_text:
            raise ValueError("scripted or incomplete control fixture")
        css = re.sub(r"/\*.*?\*/", "", "\n".join(self.css), flags=re.S)
        if RULE.sub("", css).strip():
            raise ValueError("unrecognized fieldset stylesheet")
        self.rules = {}
        for selector, body in RULE.findall(css):
            for name in selector.split(","):
                self.rules.setdefault(name.strip(), {}).update(declarations(body))

    def style(self, node):
        style = dict(self.rules.get(node["tag"], {}))
        for cls in node["attrs"].get("class", "").split():
            style.update(self.rules.get("." + cls, {}))
        return style | declarations(node["attrs"].get("style", ""))


def crash(grid, name):
    source = Document(grid, name, DIGESTS)
    node, = source.nodes
    style = source.style(node)
    lanes = name == LANES
    if (node["tag"] != "fieldset" or node["text"].strip() or
            style != {"display": "grid-lanes" if lanes else "inline-grid"} or
            not lanes and source.rules.get("*::first-line") != {}):
        raise ValueError("missing empty fieldset trigger")
    # HTML rendering §15.3.12. The native frame gets the UA padding
    # before the content box inherits it; the border remains outside it.
    em = 16
    frame = dict(available_width=784, first_line_rule=not lanes, grid_profile=int(lanes),
                 margin_left=2, margin_right=2, padding_top=.35*em, padding_bottom=.625*em,
                 padding_left=.75*em, padding_right=.75*em,
                 border_top=2, border_bottom=2, border_left=2, border_right=2)
    return case(node["line"], "crash", boxes.template(style) + ";min-inline-size:min-content",
                "fieldset-crash", "no crash", context=frame)


def _panel_style(doc, node):
    style = doc.style(node)
    if node["text"].strip():
        raise ValueError("unexpected control content")
    if node["tag"] in ("fieldset", "button"):
        if any(style.pop(k, None) != "0" for k in ("margin", "border", "padding")) or style.pop(
                "appearance", None) != "none":
            raise ValueError("expected fully reset control")
    if "grid-row" in style:
        start, *end = style.pop("grid-row").split("/")
        style["grid-row-start"] = start.strip()
        if end:
            style["grid-row-end"] = end[0].strip()
    if "background-color" in style:
        colors = {"red": "rgb(255, 0, 0)", "green": "rgb(0, 128, 0)"}
        style["background-color"] = colors[style["background-color"]]
    return style


def panels(grid, name, ref):
    test, target = (Document(grid, path, DIGESTS) for path in (name, ref))
    if (len(test.nodes) != len(target.nodes)*3 or not target.nodes or
            any(test.rules[tag] != target.rules[tag] for tag in ("html", "body"))):
        raise ValueError("incomplete control comparison")
    rows = []
    for i, node in enumerate(target.nodes):
        j = i*3
        tree = test.nodes[j:j+3]
        if (node["parent"] != -1 or [n["parent"] for n in tree] != [-1, j, j+1]
                or tree[1]["tag"] not in ("fieldset", "button")):
            raise ValueError("invalid control tree")
        styles = [_panel_style(test, n) for n in tree]
        row = formatting_context._panel(tree, styles, _panel_style(target, node), False)
        row["context"][tree[1]["tag"] + "_host"] = True
        rows.append(row | dict(panel_index=i, reference=ref))
    return rows
