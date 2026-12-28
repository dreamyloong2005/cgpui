"""Content-basis subjects: Ahem, generated blocks, atomic inlines and nested Flex."""
import re

from .flows_source import Panel, cascade
from .position_source import declarations
from .reference_alignment_source import geometry, run
from .reference_content_flow import floated, spaced
from .reference_content_ink import brushes
from .reference_source import local_pair

TARGET = re.compile(r"flexbox-flex-basis-content-00[1-4][ab]\.html")
_TAGS = {"ib", "float", "inneritem", "canvas"}


class Content(Panel):
    def __init__(self, path, url):
        super().__init__(path, url)
        if self.scripts or self.caption or self.headings:
            raise ValueError("unexpected content-basis prose or script")
        self.generated = {}
        self.styles = [re.sub(r"\.([\w-]+)::before\s*\{([^{}]*)\}", self._before,
                              css.replace("innerItem", "inneritem")) for css in self.styles]
        cascade(self, 16)
        for root in self.roots:
            for node in root["children"]:
                if style := self.generated.get(node["attrs"].get("class")):
                    if node["children"] or node.get("text"):
                        raise ValueError("mixed generated content")
                    node["children"].append(dict(tag="div", style=style, children=[]))

    def _before(self, match):
        style = dict(declarations(match[2]))
        if style.pop("content") != "''" or style.get("display") != "block":
            raise ValueError("expected one empty generated block")
        self.generated[match[1]] = style
        return ""

    def handle_starttag(self, tag, attrs):
        if tag not in _TAGS:
            return super().handle_starttag(tag, attrs)
        data = dict(attrs)
        if len(data) != len(attrs):
            raise ValueError("duplicate attribute")
        image = {}
        if tag == "canvas":
            for key, default in (("width", "300"), ("height", "150")):
                n = data.pop(key, default)
                if not n.isdigit() or not 0 < int(n) <= 4096:
                    raise ValueError("unbounded canvas")
                image["image_" + key] = int(n)
        super().handle_starttag("div", list(data.items()))
        self.stack[-1].update(source_tag=tag, bitmap=image)

    def handle_endtag(self, tag):
        if tag in _TAGS:
            if not self.stack or self.stack[-1].get("source_tag") != tag:
                raise ValueError("mismatched atomic element")
            node = self.stack[-1]
            super().handle_endtag("div")
            node["tag"] = node.pop("source_tag")
            return
        super().handle_endtag(tag)


def _native(node, depth=0):
    s = node["style"]
    box = geometry(s, child=depth > 0)
    if s.get("display") == "flex":
        box["flex"] = True
    if node.get("text"):
        if not s["font"].endswith(" Ahem"):
            raise ValueError("expected Ahem")
        box.update(run(node, "", 16))
    if node.get("bitmap"):
        box.update(node["bitmap"])
    if depth > 1:
        if s.get("float") == "left":
            box["float_left"] = True
        if s.get("display") == "inline-block" or node["tag"] == "canvas":
            box["inline_block"] = True
    if node["children"]:
        box["children"] = [_native(n, depth + 1) for n in node["children"]]
    return box


def collect(path, row, ref):
    try:
        test, control = local_pair(path, row, ref, Content)
        if test.ahem != control.ahem:
            raise ValueError("different font sources")
        boxes, expected = [], []
        subjects, targets = [], []
        for source, target in zip(test.roots, control.roots, strict=True):
            if source["style"].get("display") != "flex":
                raise ValueError("no flex host")
            boxes.append(dict(_native(source), available_width=test.available))
            subjects.append(brushes(source))
            targets.append(brushes(target))
            expected.append(spaced(source, target) if test.ahem else floated(source, target, control.available))
        return [dict(kind="reftest", name=path.name, reference=ref, comparison="content-basis-boxes",
                     boxes=boxes, expected=expected, surface=dict(basis=subjects), basis_controls=targets)]
    except (ValueError, TypeError, KeyError, IndexError, ZeroDivisionError):
        return []
