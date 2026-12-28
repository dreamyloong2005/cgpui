"""Inert diagram fixtures, backed by pinned resources and literal mutations."""
from functools import lru_cache
import re

from . import square_replaced, square_events, geometry_table
from .square_mutations import snapshots
from .geometry_source import FlexFixture
from .geometry_replaced import asset as asset_url
from . import square_local, square_image_load, square_transparency
from .reference_source import Diagram


@lru_cache(maxsize=8)
def reference(root, url):
    target = Diagram(root / url.lstrip("/"), url)
    return "".join(target.caption), square_local.blocks(target)


class Source(FlexFixture):
    def __init__(self, path, folder):
        self.refs = []
        self.images = {}
        super().__init__(path, folder)

    def handle_starttag(self, tag, attrs):
        if (tag == "div" and self.path.suffix == ".html" and self.stack
                and self.nodes[self.stack[-1]]["tag"] == "p"):
            self.handle_endtag("p")
        a = dict(attrs)
        if tag == "link" and a.get("rel") in ("match", "mismatch"):
            self.refs.append([asset_url(self, a["href"]), "==" if a["rel"] == "match" else "!="])
        if tag == "meta" and "http-equiv" in a:
            raise ValueError("document refresh or headers")
        if tag == "rect" and self.stack and self.nodes[self.stack[-1]]["tag"] == "svg":
            return square_replaced.rect(self, attrs)
        if tag == "svg" and a.get("height") == a.get("width") == "100%":
            super().handle_starttag(tag, [(k, v) for k, v in attrs if k not in ("width", "height")])
            self.nodes[-1]["attrs"].update(width="100%", height="100%")
            return
        super().handle_starttag(tag, attrs)

    def handle_startendtag(self, tag, attrs):
        if tag == "rect":
            return self.handle_starttag(tag, attrs)
        super().handle_startendtag(tag, attrs)

    def handle_endtag(self, tag):
        if tag == "div" and self.path.suffix == ".html" and len(self.stack) >= 2:
            square_replaced.close_canvas(self)
        super().handle_endtag(tag)

    def replaced(self, tag, data, safe):
        if tag != "img":
            return super().replaced(tag, data, safe)
        if data.keys() == {"id"}:
            return dict(pending_image=True)
        return square_replaced.image(self, asset_url(self, data["src"]), data, safe)

    def stages(self, row):
        if self.executable and not self.scripts:
            raise ValueError("unrecognized document event")
        # Unscripted HTML allows a chain of divs open at EOF.
        open_divs = (not self.scripts and self.path.suffix == ".html" and
                     all(self.nodes[i]["tag"] == "div" for i in self.stack))
        if (self.stack and not open_divs) or self.loose_text or self.refs != row["references"]:
            raise ValueError("unsupported document or reference links")
        waiting = self.document_attrs.get("html", {}).get("class") == "reftest-wait"
        if waiting and not self.scripts:
            raise ValueError("missing readiness handler")
        body = self.document_attrs.get("body", {}).get("style", "")
        onload = self.document_attrs.get("body", {}).get("onload", "")
        if body and not re.fullmatch(r"\s*height\s*:\s*\d+px\s*;?\s*", body):
            raise ValueError("unsupported body style")
        if any(set(attrs) - {"xmlns", "lang"} - ({"class"} if tag == "html" and waiting else set())
               - ({"style"} if tag == "body" and body else set())
               - ({"onload"} if tag == "body" and onload == "go()" and not waiting else set())
               for tag, attrs in self.document_attrs.items()):
            raise ValueError("document-level attributes")
        css = "\n".join(self.css)
        if body:
            css += "\nbody { " + body + " }"
        if self.path.suffix in (".xht", ".xhtml"):
            css = re.sub(r"<!\[CDATA\[(.*?)\]\]>", r"\1", css, flags=re.S)
        rules = re.sub(r"/\*.*?\*/", "", css, flags=re.S)
        geometry_table.declarations(self.nodes, css)
        if re.search(r"@import|url\(|@keyframes|@container|@media|\\|flex-line-count|\bbalance\b", rules, re.I):
            raise ValueError("external, conditional or dynamic style")
        first, text = square_local.caption(self.nodes)
        if any(n.get("decorative_rect") for n in self.nodes):
            raise ValueError("SVG child paint")
        if first >= len(self.nodes):
            raise ValueError("missing diagram")
        ref = self.refs[0][0]
        caption, expected = reference(self.grid.parents[1], ref)
        if text != " ".join(caption.split()) or bool(first) != bool(caption):
            raise ValueError("different captions")
        stages = [self.nodes]
        if any(n.get("image", {}).get("pending_image") for n in self.nodes):
            if not waiting or len(self.scripts) != 1 or re.search(r"reftest-wait|\bhtml\b|\[src", rules, re.I):
                raise ValueError("unsupported async image source")
            stages = square_image_load.stages(self.scripts[0], self.nodes)
        elif self.scripts:
            if waiting and re.search(r"reftest-wait|\bhtml\b", rules, re.I):
                raise ValueError("readiness-dependent CSS")
            script = "\n".join(self.scripts)
            stages = square_events.removal(script, self.nodes) if onload else snapshots(script, self.nodes, waiting)
        square_transparency.annotate(stages, self.images)
        return first, expected, [dict(css=css, nodes=ns, selector="*", check_wrapper=True)
                                 for ns in stages]
