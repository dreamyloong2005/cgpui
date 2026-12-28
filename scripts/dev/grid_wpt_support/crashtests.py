"""Pass static WPT crash triggers to native Grid layout, not just CSS parsing.

Use a deliberately small authored CSS subset. Computing a browser style first
could expand repeat(), clamp an integer, or drop the very input under test.
"""
from collections import defaultdict
import re

from . import boxes, crash_containment, crash_lanes, crash_mutations, descendants, lanes_crashtests
from . import crash_observers, crash_table_cell, paged_grid
from .fixtures import Fixture
from . import fieldset
from .parsing_cases import case, unsupported

_RULE = re.compile(r"([.#][\w-]+(?:\s*>\s*div){0,2})\s*\{([^{}]*)\}\s*")
_TRACKS = {"grid", "grid-template-columns", "grid-template-rows", "grid-template-areas",
           "grid-auto-flow", "column-gap", "justify-items"}
_ITEM = {"grid-column", "grid-row", "grid-column-start", "grid-row-start"}
_BOX = {"width", "height", "background"}


class _Source(Fixture):
    def handle_starttag(self, tag, attrs):
        data = dict(attrs)
        if len(self.stack) >= 8 or len(data.get("style") or "") > 2048:
            raise ValueError("crash fixture exceeds adapter limits")
        if (len(data) != len(attrs)
                or tag not in {"html", "head", "body", "title", "meta", "link", "style", "div", "p"}
                or any(k.startswith("on") for k in data)
                or (tag == "link" and data.get("rel") not in ("help", "author"))
                or (tag == "meta" and "http-equiv" in data)
                or (tag in ("html", "body", "head", "style", "p") and attrs)
                or (tag == "div" and data.keys() - {"id", "class", "style"})):
            raise ValueError("crash needs scripts, external styles or unsupported markup")
        super().handle_starttag(tag, attrs)


def _apply(style, source):
    for declaration in source.split(";"):
        if not declaration.strip():
            continue
        key, sep, value = declaration.partition(":")
        key, value = key.strip(), value.strip()
        if (not sep or key in style or key not in _TRACKS | _ITEM | _BOX | {"position", "display"}
                or not re.fullmatch(r'[\w .,"/()\[\]-]+', value)
                or re.search(r"\d{5}|\b(?:inherit|revert|unset)\b", value)
                or set(re.findall(r"([\w-]+)\(", value)) - {"repeat", "minmax"}
                or any(int(n) > 4096 for n in re.findall(r"\d+", value))):
            raise ValueError("unsupported crash declaration or numeric range")
        if ((key == "background" and value != "green") or
                (key == "position" and value not in ("relative", "absolute"))):
            raise ValueError("unsupported crash box style")
        style[key] = value


def _styles(source):
    nodes = source.nodes
    if (source.stack or source.executable or source.loose_text or len(nodes) > 64
            or sum(map(len, source.css)) > 16384):
        raise ValueError("complex or incomplete crash document")
    styles = [{} for _ in nodes]
    for sheet in source.css:
        sheet = sheet.strip()
        while sheet:
            match = _RULE.match(sheet)
            if not match:
                raise ValueError("unsupported crash selector")
            selector, body = match.groups()
            for i, node in enumerate(nodes):
                ancestor = i
                for _ in range(selector.count(">")):
                    if ancestor < 0 or nodes[ancestor]["tag"] != "div":
                        ancestor = -1
                        break
                    ancestor = nodes[ancestor]["parent"]
                if ancestor < 0:
                    continue
                attrs = nodes[ancestor]["attrs"]
                name = selector.split(">")[0].strip()[1:]
                if (attrs.get("id") == name if selector.startswith("#") else
                        name in attrs.get("class", "").split()):
                    _apply(styles[i], body)
            sheet = sheet[match.end():]
    for style, node in zip(styles, nodes, strict=True):
        _apply(style, node["attrs"].get("style", ""))
    return styles


def _translate(source, lanes=False):
    nodes, styles = source.nodes, _styles(source)
    if lanes:
        return lanes_crashtests.empty_repeat(nodes, styles)
    children = defaultdict(list)
    for i, node in enumerate(nodes):
        if node["tag"] == "p" and node["parent"] == -1 and not node.get("offsets"):
            continue  # introductory prose, outside of the layout subtree
        if node["tag"] != "div" or (node["text"].strip() and node["parent"] == -1):
            raise ValueError("crash needs text or non-Grid layout")
        children[node["parent"]].append(i)
    if len(children[-1]) != 1:
        raise ValueError("expected one isolated crash subtree")
    root, = children[-1]
    options = {}
    if styles[root] == {"width": "min-content"} and len(children[root]) == 1:
        root, = children[root]
        if "width" in styles[root]:
            raise ValueError("independent child size in min-content wrapper")
        styles[root]["width"] = "min-content"
        options["adaptation"] = "one auto-width Grid in plain min-content wrapper: inline-size:min-content"

    def template(n):
        style = styles[n]
        if style.get("display") != "grid" or style.get("position", "relative") != "relative":
            raise ValueError("unsupported crash grid formatting context")
        if "grid" in style and _TRACKS.intersection(style) != {"grid"}:
            raise ValueError("ambiguous grid shorthand cascade")
        return boxes.template(style) + (";grid:" + style["grid"] if "grid" in style else "")

    def item(n):
        style = styles[n]
        box = boxes.dimensions(style)
        box["declarations"] = boxes.declarations(style, _ITEM)
        if label := nodes[n]["text"].strip():
            parent = styles[nodes[n]["parent"]]
            if (children[n] or style.keys() - _ITEM or not re.fullmatch(r"[a-zA-Z0-9]{1,48}", label)
                    or not any(parent.get("grid-template-" + axis) == "subgrid" for axis in ("rows", "columns"))):
                raise ValueError("unsupported crash text outside a subgrid leaf")
            box.update(text_em=16, **{f"text_char_{i}": ord(ch) for i, ch in enumerate(label)})
        if box.get("absolute") and styles[nodes[n]["parent"]].get("position") != "relative":
            raise ValueError("external containing block")
        if "display" in style:
            box.update(template=template(n), children=[item(i) for i in children[n]])
        elif style.keys() - _BOX - _ITEM - {"position"}:
            raise ValueError("unsupported non-grid crash item")
        elif children[n]:
            if any(children[i] or styles[i].keys() - _BOX for i in children[n]):
                raise ValueError("complex intrinsic crash content")
            box.update(descendants.content(n, nodes, styles, children))
        return box

    style = styles[root]
    if _ITEM.intersection(style) or (not children[root] and not _TRACKS.intersection(style)):
        raise ValueError("missing crash grid or external placement")
    css = template(root)
    return case(nodes[root]["line"], "crash", css, expected="no crash",
                context=boxes.root_box(style, {}), children=[item(i) for i in children[root]],
                **options)


def collect(grid, paths, browser):
    results = {}
    for name in paths:
        try:
            if name == crash_observers.NAME:
                results[name] = [crash_observers.request(grid)]
                continue
            if name == crash_table_cell.NAME:
                results[name] = [crash_table_cell.request(grid)]
                continue
            if name == paged_grid.TALL:
                results[name] = [paged_grid.column(grid)]
                continue
            if name in (fieldset.FIRST, fieldset.LANES):
                results[name] = [fieldset.crash(grid, name)]
                continue
            if name in crash_containment.DIGESTS:
                results[name] = [crash_containment.request(grid / name, name)]
                continue
            if name in crash_lanes.DIGESTS:
                results[name] = [crash_lanes.request(grid / name, name)]
                continue
            if name in crash_mutations.DIGESTS:
                results[name] = [crash_mutations.request(grid / name, name)]
                continue
            results[name] = [_translate(_Source(grid / name, grid), name.startswith("grid-lanes/"))]
        except ValueError as error:
            results[name] = [unsupported(1, str(error))]
    return results
