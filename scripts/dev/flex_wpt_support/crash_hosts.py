"""Transformed containing blocks and a retained, leading anonymous item."""
import re

from .crash_source import CrashSource, styles
from .position_source import declarations

HOSTS = {"mixed-containing-blocks-crash.html", "contain-size-layout-abspos-flex-container-crash.html"}


class Host(CrashSource):
    def __init__(self, path):
        self.onload = self.stray_end = False
        super().__init__(path)
        if self.onload:
            _rotated(self)
        else:
            _translated(self)

    def handle_starttag(self, tag, attrs):
        if tag == "body" and attrs == [("onload", "boom()")] and not self.onload and not self.roots:
            self.onload = True
            return
        if self.onload and tag == "div" and self.stack and self.stack[-1]["text"].strip():
            node = self.stack[-1]
            if node["children"] or "prefix" in node:
                raise ValueError("unexpected leading text")
            node["prefix"], node["text"] = node["text"], ""
        super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag == "div" and not self.stack and self.roots and not self.stray_end:
            # HTML ignores the unmatched trailing </div> in the translated fixture.
            self.stray_end = True
            return
        super().handle_endtag(tag)


def _translated(doc):
    styles(doc)
    root, = doc.roots
    relative, = root["children"]
    ordinary, absolute = relative["children"]
    match = re.fullmatch(r"translateX\((-?\d+)px\)", root["style"].pop("transform"))
    if (doc.scripts or not match or root["style"] != {"display": "flex", "flex-direction": "column"}
            or relative["style"] != {"position": "relative"} or absolute["style"] != {"position": "absolute"}
            or not ordinary["text"].strip() or not absolute["text"].strip()):
        raise ValueError("unexpected mixed containing blocks")
    root["host"] = ["@translate-x", match[1]]


def _rotated(doc):
    root, = doc.roots
    child, = root["children"]
    script, = doc.scripts
    style, = doc.css
    if (doc.stray_end or root["attrs"] != {"id": "flex-container"} or child["attrs"] != {"id": "c"}
            or not root["prefix"].strip() or root["text"].strip() or child["text"].strip() or child["children"]
            or "".join(script.split()) != "functionboom(){letflex=document.getElementById('flex-container');"
               "letc=document.getElementById('c');flex.removeChild(c);}"):
        raise ValueError("unexpected removal operation")
    # columns:0 is invalid and therefore does not set up fragmentation.
    match = re.fullmatch(r"\s*html\s*\{\s*columns:\s*0\s*\}\s*body\s*\{\s*transform:\s*"
                         r"rotate\((-?\d+)deg\);\s*\}\s*#flex-container\s*\{([^{}]+)\}\s*", style)
    if not match:
        raise ValueError("expected a rotated outer block")
    props = dict(declarations(match[2]))
    if (props.pop("contain") != "size layout" or props.keys() != {"position", "display", "width", "height"}
            or props["position"] != "absolute" or props["display"] != "flex"):
        raise ValueError("expected an absolutely positioned size and layout container")
    root.update(style=props, host=["@contain-size-layout"], remove=0)
    child["style"] = {}
    doc.roots = [dict(style={}, block_host=True, children=[root], text="", host=["@rotate", match[1]])]
