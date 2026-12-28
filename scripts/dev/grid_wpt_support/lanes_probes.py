"""Checked, static Grid Lanes boxes for CSSOM auto-repeat assertions."""
from collections import defaultdict
import re

from . import boxes
from .fixtures import Fixture
from .harness_sources import declarations
from .parsing_cases import TRACKS, case

_RULE = re.compile(r"(img|[.#][\w-]+(?:\s*>\s*div)?)\s*\{([^{}]*)\}\s*")
_SIZES = {"width", "height"}
_ROOT = {"display", *TRACKS, "gap", "fit-tolerance", "max-width", *_SIZES}


def matches(nodes, i, selector):
    if selector == "img":
        return nodes[i]["tag"] == "img"
    if ">" in selector:
        if nodes[i]["tag"] != "div" or nodes[i]["parent"] < 0:
            return False
        selector = selector.partition(">")[0].strip()
        i = nodes[i]["parent"]
    attrs = nodes[i]["attrs"]
    if selector.startswith("#"):
        return selector[1:] == attrs.get("id")
    return selector[1:] in attrs.get("class", "").split()


def _styles(nodes, sheets):
    styles = [{} for _ in nodes]
    for sheet in sheets:
        text = sheet.strip()
        while text:
            rule = _RULE.match(text)
            if not rule:
                raise ValueError("unknown auto-repeat selector")
            values = declarations(rule[2])
            for i, style in enumerate(styles):
                if matches(nodes, i, rule[1]):
                    if style.keys() & values.keys():
                        raise ValueError("overlapping auto-repeat declarations")
                    style.update(values)
            text = text[rule.end():]
    for style, node in zip(styles, nodes, strict=True):
        style.update(declarations(node["attrs"].get("style", "")))
    return styles


class Document(Fixture):
    def __init__(self, path, grid):
        self.scripts_seen = []
        super().__init__(path, grid)
        if (self.stack or self.special or self.loose_text or len(self.nodes) > 512 or
                self.scripts_seen != ["/resources/testharness.js", "/resources/testharnessreport.js", ""]):
            raise ValueError("incomplete or dynamic lane document")
        self.program, = self.scripts
        self.children, self.ids = defaultdict(list), {}
        for i, node in enumerate(self.nodes):
            if node["text"].strip():
                raise ValueError("text in lane item")
            self.children[node["parent"]].append(i)
            if "id" in node["attrs"]:
                name = node["attrs"]["id"]
                if not name or name in self.ids:
                    raise ValueError("missing or duplicate lane ID")
                self.ids[name] = i
        self.styles = _styles(self.nodes, self.css)

    def handle_starttag(self, tag, attrs):
        data = dict(attrs)
        allowed = {"html": (), "head": (), "body": (), "style": (), "title": (), "script": {"src"},
                   "div": {"class", "style", "id"}, "img": {"id", "width", "height", "src"},
                   "link": {"rel", "href", "title"}, "meta": {"charset", "name", "content"}}
        if (tag not in allowed or len(attrs) != len(data) or data.keys() - set(allowed[tag]) or
                (tag == "link" and data.get("rel") not in ("help", "author")) or
                "" in self.scripts_seen or len(self.stack) > 4):
            raise ValueError("unknown or dynamic lane probe markup")
        if tag == "script":
            self.scripts_seen.append(data.get("src", ""))
        super().handle_starttag(tag, attrs)

    def handle_data(self, data):
        if self.special == "script":
            self.line = self.getpos()[0]
        super().handle_data(data)

    def _child(self, i, image):
        node, style = self.nodes[i], self.styles[i]
        if image:
            # Author CSS sets both dimensions and the aspect ratio, so
            # img's HTML presentation hints do not supply natural sizes.
            if (node["tag"] != "img" or style.keys() != _SIZES | {"display", "aspect-ratio"} or
                    style["display"] != "block" or style["height"] != "auto" or
                    not re.fullmatch(r"\d+(?:\.\d+)?%", style["width"])):
                raise ValueError("expected a percentage-width replaced image")
            asset = node["image"]
            return dict(image_width=asset["image_width"], image_height=asset["image_height"],
                        declarations=boxes.declarations(style, _SIZES | {"aspect-ratio"}))
        if node["tag"] != "div" or style.keys() - _SIZES - {"grid-column", "grid-row"}:
            raise ValueError("unsupported auto-repeat item")
        leaf = dict(declarations=boxes.declarations(style, style))
        if self.children[i]:
            block, = self.children[i]
            content = self.styles[block]
            if self.children[block] or content.keys() != _SIZES or self.nodes[block]["tag"] != "div":
                raise ValueError("expected one fixed-size inner block")
            leaf.update(block_width=boxes.px(content["width"]), block_height=boxes.px(content["height"]))
        return leaf

    def read(self, line, i, prop, expected):
        image = prop == "rect-ratio"
        target = i
        if image:
            i = self.nodes[target]["parent"]
        if i < 0 or not 1 <= len(self.children[i]) <= 128 or self.nodes[i]["tag"] != "div":
            raise ValueError("expected a nonempty lane container")
        style = self.styles[i]
        track, = style.keys() & set(TRACKS)
        if (style.get("display") != "grid-lanes" or style.keys() - _ROOT or
                not re.search(r"\brepeat\(\s*auto-(?:fill|fit)\s*,", style[track]) or
                prop not in (track, "offsetWidth", "rect-ratio")):
            raise ValueError("unexpected lane auto-repeat host or read")
        rows = track == "grid-template-rows"
        context = dict(grid_profile=1, lane_probe=True, lane_rows=rows)
        for dimension in style.keys() & (_SIZES | {"max-width"}):
            value = boxes.px(style[dimension])
            if not 0 <= value <= 65535:
                raise ValueError("invalid lane host dimension")
            context[dimension.replace("-", "_")] = value
        parent = self.nodes[i]["parent"]
        if parent >= 0:
            if (rows or image or "width" in style or "max-width" not in style or
                    self.styles[parent] != {"float": "left"} or self.nodes[parent]["parent"] != -1 or
                    self.children[parent] != [i]):
                raise ValueError("unsupported containing block for lane probe")
            context["float_room"] = boxes.root_box({"display": "block"}, {})["width"]
        elif "max-width" in style or ("height" if rows else "width") not in context:
            raise ValueError("missing definite lane size")
        if image:
            if rows:
                raise ValueError("expected a column image lane")
            context["lane_image"] = self.children[i].index(target) + 1
        children = [self._child(j, image) for j in self.children[i]]
        css = boxes.declarations(style, {"display", track, "gap", "fit-tolerance"})
        return case(line, "resolved", css, prop, expected, context=context, children=children)
