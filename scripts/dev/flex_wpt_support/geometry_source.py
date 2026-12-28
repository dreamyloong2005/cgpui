"""Inert check-layout-th.js input. Reuse the Grid fixture reader, never its geometry."""
import re

from grid_wpt_support.fixtures import Fixture, TAGS
from .geometry_hit import hit_program, pseudo
from .geometry_changes import changed
from .geometry_assertions import Assertions
from .geometry_events import event_phases
from .geometry_generators import generated
from .geometry_scroll_sources import scroll_program
from .geometry_scroll_probe import calibrated
from .geometry_phases import body_flex, special
from .geometry_svg import decorative_rect, svg_root
from . import geometry_table
from . import geometry_replaced


class FlexFixture(Fixture):
    doctype = False
    tags = TAGS | geometry_table.TAGS | geometry_replaced.TAGS | {"x-flexbox", "x-word-h", "x-word-v", "x-item", "flexbox", "flex-item",
                   "hr", "fieldset", "legend", "svg", "a", "ul", "li"}

    def handle_decl(self, decl):
        self.doctype = decl.lower().startswith("doctype html")

    def sheet(self, href):
        url = geometry_replaced.asset(self, href)
        if url == "/fonts/ahem.css":
            return
        if url not in ("/css/css-flexbox/support/flexbox.css", "/css/css-flexbox/support/test-style.css"):
            raise ValueError(f"unsupported external stylesheet: {url}")
        self.css.append((self.grid / "support" / url.rsplit("/", 1)[1]).read_text(encoding="utf-8"))

    def replaced(self, tag, data, safe):
        return geometry_replaced.replaced(self, tag, data, safe)

    def handle_starttag(self, tag, attrs):
        if tag == "length" and not attrs and self.stack and self.nodes[self.stack[-1]]["tag"] == "pre":
            return self.handle_data("<length>")
        if self.stack and self.nodes[self.stack[-1]]["tag"] == "svg":
            raise ValueError("unsupported SVG content")
        if any(k.startswith("on") and (tag, k) != ("body", "onload") and
               (tag, k, v) != ("img", "onload", "imageLoaded()") for k, v in attrs):
            raise ValueError("unsampled event handler")
        if tag in ("select", "option") and attrs:
            raise ValueError("unsupported select attributes")
        super().handle_starttag(tag, attrs)
        if tag == "div":
            self.nodes[-1]["attrs"].update({k: v or "" for k, v in attrs if k.startswith("check-")})
        if tag in geometry_table.TAGS:
            geometry_table.attributes(self.nodes[-1], tag, attrs)
        if tag == "svg":
            svg_root(self.nodes[-1], dict(attrs))
        if tag in geometry_replaced.TAGS:
            geometry_replaced.attributes(self, tag, dict(attrs))

    def handle_startendtag(self, tag, attrs):
        if tag == "rect" and self.stack and self.nodes[self.stack[-1]]["tag"] == "svg":
            decorative_rect(self.nodes[self.stack[-1]], dict(attrs))
        else:
            super().handle_startendtag(tag, attrs)

    def snapshots(self):
        if self.stack:
            raise ValueError("unclosed HTML element")
        scripts = [*self.scripts, self.document_attrs.get("body", {}).get("onload", "")]
        program = "\n".join(scripts).strip()
        ready = re.fullmatch(r"document\.fonts\.ready\.then\(\s*\(\)\s*=>\s*(.*?)\s*\);?", program, re.S)
        if ready:
            program = ready[1].strip().removeprefix("{").removesuffix("}").strip()
        tests = {}
        stages = None
        match = re.fullmatch(r"""checkLayout\(\s*(['"])([\w#., >+*-]+)\1\s*\)\s*;?""", program)
        if phases := event_phases(program, self):
            stages = phases
            selector, nodes, before = stages[-1]["selector"], stages[-1]["nodes"], None
        elif match:
            selector, nodes, before = match[2], self.nodes, None
        elif "document.elementFromPoint(" in program:
            tests = hit_program(program, self.nodes)
            selector, nodes, before = "*", self.nodes, None
        elif "verticalScrollbarWidth(" in program or "var scrollbarSize =" in program:
            tests, nodes = calibrated(program, self.nodes)
            selector, before = "*", None
        elif "checkLayout(" not in program and (".scrollWidth" in program or ".scrollHeight" in program):
            tests = scroll_program(program, self.nodes)
            selector, nodes, before = "*", self.nodes, None
        elif "checkLayout(" not in program:
            tests = Assertions(program, self.nodes).read()
            if "promise_setup" in program:
                tests["anonymous_items"] = True
            selector, nodes, before = "*", self.nodes, None
        elif matrix := generated(self):
            selector, nodes, before = matrix
        elif phases := special(program, self.nodes):
            stages = phases
            selector, nodes, before = phases[-1]["selector"], phases[-1]["nodes"], None
        else:
            selector, nodes, before = changed(program, self.nodes)
        if selector == "body":
            selector = "body > *"
        if not tests and selector in ("*", "html"):
            raise ValueError("document element selector")
        classes = self.document_attrs.get("body", {}).get("class", "")
        if any(set(attrs) - {"onload", "lang", "xmlns", "style"} - ({"class"} if tag == "body" else set())
               for tag, attrs in self.document_attrs.items()):
            raise ValueError("unsupported html/body attributes")
        css = re.sub(r"""@import\s+['"]/fonts/ahem\.css['"];""", "", "\n".join(self.css))
        for tag, attrs in self.document_attrs.items():
            if "style" in attrs:
                if not re.fullmatch(r"\s*(?:width|height)\s*:\s*\d+px\s*;?\s*", attrs["style"]):
                    raise ValueError("unsupported html/body style")
                css += f"\n{tag} {{ {attrs['style']} }}"
        rules = re.sub(r"/\*.*?\*/", "", css, flags=re.S)
        if re.search(r"@import|url\(|@keyframes|@container|flex-line-count|\bbalance\b", rules, re.I):
            raise ValueError("unsupported external, dynamic, or draft CSS rule")
        if not stages:
            stages = [dict(nodes=tree, selector=selector) for tree in ([nodes] if before is None else [before, nodes])]
        sources = []
        pending = [n for n in self.nodes if n.get("image", {}).get("pending_image")]
        if pending and (len(pending) != 1 or not stages[-1].get("anonymous_items") or
                        any(n.get("image", {}).get("pending_image") for n in stages[-1]["nodes"])):
            raise ValueError("image handler requires one load mutation")
        geometry_table.declarations(self.nodes, css)
        for stage in stages:
            sheet, tree = body_flex(css, stage["nodes"], classes) if classes else (css, stage["nodes"])
            if height := stage.get("body_height"):
                sheet += f"\nbody {{ height:{height} }}"
            if cls := stage.get("add_class"):
                selector = "." + cls + " "
                if sheet.count(selector) != 1 or any(cls in n["attrs"].get("class", "").split() for n in tree):
                    raise ValueError("unsupported body class selector")
                sheet = sheet.replace(selector, "body ")
            sources.append(dict(stage, css=sheet, nodes=tree, check_wrapper=True,
                                quirks=not self.doctype,
                                loose_text=self.loose_text, **tests))
            if "hit" in tests:
                pseudo(sources[-1])
        return sources
