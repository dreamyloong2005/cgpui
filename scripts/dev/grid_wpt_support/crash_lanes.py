"""Complete audited L3 triggers: all six auto-fit roots, nested grids and numeric var()."""
from hashlib import sha256
import re

from . import boxes, layout_labels
from .parsing_cases import case
from .parsing_fixtures import Fixture

SUBGRID = "grid-lanes/subgrid/grid-subgridded-to-grid-lanes/"
BASELINE = SUBGRID + "grid-lanes-subgrid-baseline-crash.html"
WRONG = SUBGRID + "subgrid-in-wrong-axis-with-atuo-repeat-crash.html"
BOUND = "grid-lanes/tentative/parsing/grid-lanes-shorthand-crash.html"
AUTO = "grid-lanes/track-sizing/auto-repeat/column-auto-fit-no-items-crash.html"
LARGE = "firefox-bug-2058181-crash.html"
KEYWORDS = "grid-lanes/tentative/grid-lanes-direction-style-map-crash.html"
DIGESTS = {
    KEYWORDS: "aac9672a2d9b60a3d6ff2de71948e0ff5c59c133907ca555f9bed1195473a372",
    BASELINE: "2df997a5c5e5b5c82ec0db203c64c5bcf45d76eb205908eab3948b9c80db526c",
    WRONG: "8cec5fc9e540b16e0904148dbc51e2718a48123a0107a3ac3700499e0d19ccbe",
    BOUND: "2af2db64651d77745c60c78d9a2ea7ef10f1d40e810ec95bcee31cac25fd473d",
    AUTO: "d414ac05d8f237cdd41f843704b94668479c4ca2a95613f641f9b11ce6635b84",
    LARGE: "d69ff9f7b95d9970885563818373b2b648385f9cdf9c19310f48523842f46b5b",
}


class Tree(Fixture):
    TAGS = {"grid-lanes", "subgrid", "ul", "li"}

    def handle_starttag(self, tag, attrs):
        if tag in self.TAGS:
            return super().handle_starttag("div", [*attrs, ("tag", tag)])
        super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        super().handle_endtag("div" if tag in self.TAGS else tag)

    def style(self, node):
        tag = node.attrs.get("tag", "")
        if not tag:
            return super().style(node)
        result = self.rules.get(tag, {}).copy()
        result.update(super().style(node))
        for name in node.attrs.get("class", "").split():
            result.update(self.rules.get(tag + "." + name, {}))
        return result


def bindings(style):
    return boxes.declarations(style, {k for k in style if k.startswith("--")})


def request(path, name):
    if sha256(path.read_bytes()).hexdigest() != DIGESTS[name]:
        raise ValueError("unreviewed Grid crash trigger")
    tree = Tree(path)
    roots = tree.stack[0].children
    context = dict(grid_profile=1)
    if name == KEYWORDS:
        (_, script), = tree.scripts
        calls = [re.fullmatch(r't\.attributeStyleMap\.set\("grid-lanes-direction", '
                              r'new CSSKeywordValue\("([a-z-]+)"\)\);', line.strip())
                 for line in script.splitlines() if line.strip()]
        if len(calls) != 5 or not all(calls) or len(roots) != 1 or roots[0].attrs != {"id": "t"}:
            raise ValueError("unexpected lane keyword sequence")
        return case(1, "crash", "", "lane-direction-writes", "no crash", context=context,
                    to=" ".join(m[1] for m in calls),
                    adaptation="keyword writes to a retained native Grid style; not browser Typed OM")
    if name == AUTO:
        # The first flush lays out every independent sibling. The second
        # one follows removal of the only in-flow child in the final grid.
        frames = []
        for node in roots:
            style = tree.style(node)
            frame = {}
            if style.get("float") == "left":
                node, = node.children
                style = tree.style(node)
                if style.pop("width") != "auto":
                    raise ValueError("expected a shrink-to-fit trigger")
                frame["float_room"] = boxes.root_box({"display": "block"}, {})["width"]
            else:
                frame["width"] = boxes.px(style["width"])
            if style.get("position") == "relative":
                frame["relative"] = True
            frame.update(template=boxes.template(style), children=[boxes.dimensions(tree.style(c))
                                                                  for c in node.children])
            if node.attrs.get("id") == "last-item":
                frame["remove_first"] = True
            frames.append(frame)
        return case(1, "crash", "", "lane-auto-fit", "no crash", context=context, children=frames,
                    adaptation="native sibling layouts and in-flow removal")

    root, = roots
    style = tree.style(root)
    if name == BOUND:
        grid, = root.children
        item, = grid.children
        css = boxes.declarations(tree.style(grid), {"display", "grid-lanes"})
        context["width"] = boxes.px(style["width"])
        return case(1, "crash", css, "bound-template", "no crash", context=context, to=bindings(style),
                    children=[boxes.dimensions(tree.style(item))], adaptation="numeric inherited var()")
    if name == LARGE:
        # List markers, padding and margins are all disabled in the source.
        # Keep the original 32-bit count in the custom property, not a float.
        children = [layout_labels.leaf({"text": n.text, "tag": "div"}, {"native_strut": True}, style, False)
                    for n in root.children]
        return case(1, "crash", boxes.template(style), "bound-template", "no crash",
                    context=boxes.root_box(style, {}), to=bindings(style), children=children,
                    adaptation="numeric var() with authored repeat count")
    children = []
    for node in root.children:
        leaf = tree.style(node)
        if leaf.get("display") == "grid":
            children.append(dict(template=boxes.declarations(leaf, boxes.GRID | {"grid"}), children=[]))
        else:
            children.append(dict(declarations=boxes.declarations(leaf, {"place-self"})))
    return case(1, "crash", boxes.template(style), "lane-nested", "no crash",
                context=context, children=children, adaptation="nested lane grid including baseline measurement")
