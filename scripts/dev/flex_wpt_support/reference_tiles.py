"""Independent fixed tile controls, including digit inks and writing-mode panels."""
import re

from .position_panels import native
from .position_source import Source, cascade
from .reference_labels import label
from .reference_tile_flow import LABEL, PAINT, decoration, expected, signature

TARGETS = re.compile(r"/css/css-flexbox/(?:flex-flow-00[127]-ref\.html|"
                     r"reference/flexbox-flex-direction-ref\.htm|css-flexbox-row-ref\.html|"
                     r"flexbox-writing-mode-(?:00[1-9]|slr)-ref\.html)")


class Tiles(Source):
    def handle_starttag(self, tag, attrs):
        if tag == "div" and self.section == "p" and not self.strong:
            self.section = None  # HTML closes the paragraph before a block.
        super().handle_starttag(tag, attrs)

    def handle_data(self, data):
        if self.stack and re.fullmatch(r"[1-9]", data):
            if "label" in self.stack[-1]:
                raise ValueError("non-atomic text label")
            self.stack[-1]["label"] = data
        else:
            super().handle_data(data)


def _subject(host, browser):
    s = host["style"]
    if (host.get("label") or s.keys() - {"display", "width", "height", "flex-flow", "flex-wrap",
            "flex-direction", "writing-mode", "direction", "border", "margin-bottom", "background",
            "background-color"}):
        raise ValueError("unexpected tile host")
    children, keys = [], []
    for item in host["children"]:
        t = item["style"]
        if (t.keys() - {"width", "height", "float", "writing-mode"} - PAINT or "height" not in t
                or t.get("float") not in (None, "right")):
            raise ValueError("tile with unknown layout properties")
        keys.append(signature(item))
        # Flex items are blockified; float:right is only a fallback for UAs
        # with no Flex support. Labels remain attached to the source indices.
        css = {k: v for k, v in t.items() if k not in LABEL and k != "float"}
        children.append(dict(item, style=css))
    box, _ = native(dict(host, children=children))
    for item, child in zip(host["children"], box["children"], strict=True):
        if item.get("label"):
            child.update(label(item["label"], item["style"], browser))
    return box, keys


def collect(path, row, ref, browser):
    url, = row["urls"]
    name = url.removeprefix("/css/css-flexbox/")
    if path.name != name or any(v["metadata"] for v in row["variants"]):
        return []
    try:
        test = Tiles(path, url)
        control = Tiles(path.parents[url.count("/") - 1] / ref.lstrip("/"), ref)
        if (test.refs != row["references"] or control.refs or test.scripts or control.scripts or
                "".join(test.caption).strip() != "".join(control.caption).strip()):
            return []
        cascade(test)
        cascade(control)
        boxes, keys, frames, sources, targets = [], [], [], [], []
        groups = [[r] for r in control.roots] if control.roots[0]["children"] else [control.roots]
        for host, group in zip(test.roots, groups, strict=True):
            box, identities = _subject(host, browser)
            boxes.append(box)
            keys.append(identities)
            rects, panel = expected(group, host, identities)
            sources.append(decoration(host["style"]))
            frames.append(rects)
            targets.append(panel)
        return [dict(kind="reftest", name=name, boxes=boxes, reference=ref,
                     surface=dict(tiles=sources), tile_controls=targets,
                     expected=frames, identities=keys, comparison="fixed-control-border-boxes")]
    except (ValueError, TypeError, KeyError):
        return []
