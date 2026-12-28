"""Run the pinned Grid-in-lanes track getters against native subgrid layout."""
from hashlib import sha256
import json
import re

from . import boxes
from .parsing_cases import case, unsupported
from .parsing_fixtures import Fixture

FOLDER = "grid-lanes/subgrid/grid-subgridded-to-grid-lanes/track-sizing/"
NAME = re.compile(r"(column|row)-subgrid-auto-(fill-006|fit-00[23]|repeat-auto-00[1-4])\.html")
CORPUS = "a5a57bfa0987dc5cee2af109750c6474f3e228dfd752c51fcaad7f283df72c39"
AXES = {"grid-template-rows", "grid-template-columns"}
PLACEMENT = {"grid-row", "grid-column", "writing-mode"}
SIZES = {"width", "height", "min-width", "min-height"}


class Tree(Fixture):
    def handle_starttag(self, tag, attrs):
        if tag == "item":
            return super().handle_starttag("div", [*attrs, ("tag", "item")])
        super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        super().handle_endtag("div" if tag == "item" else tag)

    def block(self, node, parent=None):
        if node.text.strip() or node.attrs.keys() - {"tag", "style", "class", "id"}:
            raise ValueError("unsupported lane descendant")
        style = {}
        if parent:
            style.update(self.rules.get("." + parent.attrs["class"] + " > div", {}))
        if node.attrs.get("tag") == "item":
            style.update(self.rules["item"])
        style.update(self.style(node))
        return style


def _box(tree, node, parent):
    style = tree.block(node, parent)
    result = dict(declarations=boxes.declarations(style, PLACEMENT))
    for k in SIZES & style.keys():
        result[k.replace("-", "_")] = 0 if style[k] == "0" else boxes.px(style[k])
    if style.get("display") == "grid":
        if not node.children or style.keys() - PLACEMENT - SIZES - boxes.GRID:
            raise ValueError("expected a nested grid with measured items")
        result["template"] = boxes.declarations(style, boxes.GRID)
        result["children"] = [_box(tree, child, node) for child in node.children]
    elif node.children or style.keys() - PLACEMENT - SIZES - {"background"}:
        raise ValueError("unsupported subgrid item")
    return result


def _probe(tree, root, line, prop, expected, target):
    style = tree.block(root)
    if (len(style.keys() & AXES) != 1 or style.keys() - AXES - {"width", "height", "display", "fit-tolerance"}
            or style.get("display") not in ("grid-lanes", "inline grid-lanes") or not root.children):
        raise ValueError("expected one explicit lanes axis")
    context = dict(grid_profile=1, lane_rows="grid-template-rows" in style,
                   lane_feedback=1, lane_child_getter=target.startswith("#"))
    for key in ("width", "height"):
        if key in style:
            context[key] = boxes.px(style[key])
    return case(line, "resolved", boxes.declarations(style, AXES | {"display", "fit-tolerance"}),
                prop, expected, context=context, lane_read=target,
                children=[_box(tree, child, root) for child in root.children])


def cases(path):
    if not NAME.fullmatch(path.name):
        return [unsupported(1, "unreviewed lanes subgrid getters")]
    try:
        tree = Tree(path)
        [(line, js)] = tree.scripts
        if len(tree.stack) != 1 or tree.stack[0].text.strip():
            raise ValueError("unbalanced grid tree")
        roots = tree.stack[0].children
        if "expectedResults" in js:
            prop = "grid-template-" + re.search(r"\.gridTemplate(Columns|Rows),", js)[1].lower()
            reads = re.findall(r'\["(\w+)",\s*"([^"]+)"\]', js)
            if not reads or len(reads) != len(roots):
                raise ValueError("incomplete nested track reads")
            results = []
            for ident, expected in reads:
                parent = tree.parents[ident]
                if (len(parent.children) != 1 or parent.attrs.get("class") != "parent" or
                        tree.ids[ident].attrs.get("class") != "subgrid"):
                    raise ValueError("unexpected child getter target")
                results.append(_probe(tree, parent, line + js[:js.index('["' + ident + '"')].count("\n"),
                                      prop, expected, "#" + ident))
            return results
        [root] = roots
        if root.attrs.get("class") != "grid-lanes":
            raise ValueError("unexpected parent getter target")
        [match] = list(re.finditer(r"getPropertyValue\('([^']+)'\),\s*\"([^\"]+)\"", js))
        return [_probe(tree, root, line + js[:match.start()].count("\n"), *match.groups(), ".grid-lanes")]
    except (ValueError, KeyError, TypeError, IndexError) as error:
        return [unsupported(1, f"unsupported subgrid getter: {error}")]


def _sources(grid):
    scripts = {}
    for path in (grid / FOLDER).glob("*.html"):
        if NAME.fullmatch(path.name):
            [(_, code)] = Tree(path).scripts
            scripts[path.name] = code
    if sha256(json.dumps(scripts, sort_keys=True).encode()).hexdigest() != CORPUS:
        raise ValueError("untrusted or incomplete lane subgrid programs")
    return scripts
