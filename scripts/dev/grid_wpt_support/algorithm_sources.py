"""Inert sizing fixtures: HTML paragraph closure, append loops and canvas resize."""
import re

from . import boxes
from .reftest_edges import Document
from .reftest_header import DiagramFixture, stylesheet
from .reftest_resize import PROGRAM

APPEND = re.compile(
    r'\s*var\s+(\w+)\s*=\s*document\.getElementById\("([\w-]+)"\);'
    r'\s*var\s+(\w+)\s*=\s*document\.getElementById\("([\w-]+)"\);'
    r'\s*for\s*\(var\s+i\s*=\s*0;\s*i\s*<\s*(\d{1,4});\s*\+\+i\)\s*\{'
    r'\s*\1\.appendChild\(document\.createElement\("div"\)\);'
    r'\s*\3\.appendChild\(document\.createElement\("div"\)\);\s*\}'
    r"\s*document\.documentElement\.classList\.remove\('reftest-wait'\);\s*")


class Paragraphs(DiagramFixture):
    def handle_starttag(self, tag, attrs):
        # HTML "in body": <p> also ends a preceding open paragraph.
        if (tag == "p" and self.path.suffix == ".html" and len(self.stack) == 1
                and self.nodes[self.stack[0]]["tag"] == "p"):
            self.handle_endtag("p")
        super().handle_starttag(tag, attrs)


def _append(doc, match):
    a, first, b, second, n = match.groups()
    nodes = doc.nodes
    attrs = doc.document_attrs.get("html", {})
    if (len({a, b, "i", "document"}) != 4 or first == second or not 1 <= int(n) <= 2000
            or attrs.get("class") != "reftest-wait" or attrs.keys() - {"lang", "class"}
            or doc.document_attrs.get("body") or len(nodes) < 4
            or any("image" in node for node in nodes)):
        raise ValueError("ambiguous Grid creation program")
    indices = [j for j, v in enumerate(nodes) if v["attrs"].get("id") in (first, second)]
    if indices != [len(nodes)-4, len(nodes)-2] or [nodes[i]["attrs"]["id"] for i in indices] != [first, second]:
        raise ValueError("expected exactly two Grid append targets")
    result = nodes[:indices[0]]
    for j in indices:
        parent, child = nodes[j:j+2]
        if (parent["parent"] != -1 or child["parent"] != j or parent["tag"] != "div"
                or child["tag"] != "div" or parent["text"].strip() or child["text"].strip()):
            raise ValueError("unexpected original Grid children")
        k = len(result)
        result.extend([parent, dict(child, parent=k)])
        result.extend(dict(tag="div", parent=k, text="", line=parent["line"], attrs={}) for _ in range(int(n)))
    return result


def source(path, grid, *, dynamic=False):
    doc = (Document if dynamic else Paragraphs)(path, grid)
    if doc.stack or doc.special or doc.loose_text:
        raise ValueError("incomplete sizing diagram")
    result = dict(nodes=doc.nodes, selector="*", css=stylesheet(doc.css), check_wrapper=True)
    if dynamic:
        if doc.scripts_seen != 1 or len(doc.scripts) != 1:
            raise ValueError("expected a single inline sizing program")
        if match := APPEND.fullmatch(doc.scripts[0]):
            return result | dict(nodes=_append(doc, match), appended=int(match[5]))
        if (not (resize := PROGRAM.fullmatch(doc.scripts[0])) or resize[1] != "height"
                or any(doc.document_attrs.values()) or doc.css
                or any("!" in n["attrs"].get("style", "") for n in doc.nodes)
                or [i for i, n in enumerate(doc.nodes) if n["attrs"].get("id") == "target"] != [len(doc.nodes)-3]):
            raise ValueError("unexpected height program")
        return result | dict(height=boxes.px(resize[2]))
    if (doc.executable or any(attrs.keys() & {"id", "dir", "class", "style", "hidden"}
                              for attrs in doc.document_attrs.values()) or any("image" in n for n in doc.nodes)):
        raise ValueError("unexpected scripting, image or wrapper")
    return result
