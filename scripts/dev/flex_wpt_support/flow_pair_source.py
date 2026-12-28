"""Independent native trees for retained and static Flexbox controls."""
from copy import deepcopy
import re

from .square_local import caption as _caption
from .square_mutations import snapshots
from .square_source import Source


def _update(script, nodes, onload):
    if onload:
        pattern = (r'function\s+go\(\)\s*\{\s*document\.getElementById\("([\w-]+)"\)\.style\.width\s*='
                   r'\s*"(\d+px)";\s*document\.getElementById\("([\w-]+)"\)\.style\.flex\s*=\s*'
                   r'"(\d+ \d+ \d+px)"\s*;?\s*\}')
        m = re.fullmatch(pattern, re.sub(r"//[^\n]*", "", script).strip())
        if not m or onload != "go()" or m[1] == m[3]:
            raise ValueError("unsupported onload resize")
        after = deepcopy(nodes)
        for name, prop, value in [(m[1], "width", m[2]), (m[3], "flex", m[4])]:
            item, = [n for n in after if n["attrs"].get("id") == name]
            item["style_changes"] = [[prop, value]]
        return [nodes, after]
    if re.match(r"\s*onload\s*=", script):
        script = re.sub(r"\bwindow\.unused\s*=\s*(?=\w+\.offsetTop;)", "", script, count=1)
    top = re.fullmatch(r"""document\.body\.offsetTop;\s*document\.getElementById\('([\w-]+)'\)"""
                       r"""\.style\.top\s*=\s*'(\d+px)';""", script.strip())
    if top:
        after = deepcopy(nodes)
        item, = [n for n in after if n["attrs"].get("id") == top[1]]
        item["style_changes"] = [["top", top[2]]]
        return [nodes, after]
    return snapshots(script, nodes)


class Control(Source):
    missing = None

    def sheet(self, href):
        # The pinned tree omits this relative reference resource. An HTTP
        # 404 contributes no rules, not the test page's similarly named CSS.
        if (href == "resources/flexbox.css" and self.path.parent == self.grid / "reference" and
                not (self.path.parent / href).exists()):
            self.missing = href
            return
        super().sheet(href)


def document(path, folder, links):
    doc = (Source if links else Control)(path, folder)
    if (doc.refs != links or doc.stack or doc.loose_text or doc.executable and not doc.scripts
            or not links and doc.scripts or len(doc.scripts) > 1):
        raise ValueError("unsupported event or document structure")
    onload = doc.document_attrs.get("body", {}).get("onload", "")
    if any(attrs.keys() - {"lang", "xmlns"} - ({"onload"} if tag == "body" and onload else set())
           for tag, attrs in doc.document_attrs.items()):
        raise ValueError("document-level attributes")
    css = "\n".join(doc.css)
    rules = re.sub(r"/\*.*?\*/", "", css, flags=re.S)
    if re.search(r"@|\\|url\(|::|:(?:before|after)|(?:^|[;{])\s*content\s*:", rules, re.I):
        raise ValueError("conditional, generated or external styles")
    first, caption = _caption(doc.nodes)
    if any(n["tag"] not in {"div", "span", "canvas", "h1", "p"} for n in doc.nodes[first:]):
        raise ValueError("unsupported paired tag")
    stages = _update(doc.scripts[0], doc.nodes, onload) if doc.scripts else [doc.nodes]
    return caption, [dict(css=css, nodes=ns, start=first, selector="*", check_wrapper=True,
                          control=not links, absent_stylesheet=getattr(doc, "missing", None)) for ns in stages]
