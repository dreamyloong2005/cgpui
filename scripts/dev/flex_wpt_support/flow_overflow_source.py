"""Read only matching local overflow diagrams; dynamic code is parsed separately."""
import re

from .flows_source import Panel, cascade
from .position_source import declarations
from .reference_blocks import fuzzy_limits
from .reference_source import local_pair


class Overflow(Panel):
    def __init__(self, path, url):
        self.onload, self.generated, self.body = False, False, {}
        super().__init__(path, url)
        if self.ahem or self.headings:
            raise ValueError("unexpected font or heading")
        self.styles = [style.replace(":first-child", ":nth-child(1)") for style in self.styles]

    def handle_starttag(self, tag, attrs):
        if tag == "div" and self.section == "p":  # HTML implied end tag.
            super().handle_endtag("p")
        if tag == "body" and attrs == [("onload", "runTest()")] and not self.onload:
            self.onload = True
            attrs = []
        if tag == "br" and not attrs and len(self.stack) == 1:
            root = self.stack[0]
            root["breaks"] = root.get("breaks", 0) + 1
            return
        super().handle_starttag(tag, attrs)

    def close(self):
        super().close()
        if not self.roots and len(self.scripts) == 1:
            self.generated = True
            self.roots = [None]  # Generated markup must be expanded before cascading.


def read(path, row, dynamic):
    (ref, rel), = row["references"]
    variant, = row["variants"]
    fuzzy = fuzzy_limits(variant["metadata"])
    if rel != "==" or fuzzy and any(lo or hi < 0 for lo, hi in fuzzy):
        raise ValueError("unsupported match metadata")
    # All frame and scroll comparisons are exact, including fuzzy image controls.
    plain = dict(row, variants=[dict(variant, metadata={})])
    test, control = local_pair(path, plain, ref, Overflow, folder="reference" if "/reference/" in ref else None)
    if test.caption != control.caption:
        raise ValueError("different caption")
    if test.generated or control.generated:
        if not test.generated or not control.generated or test.onload or control.onload:
            raise ValueError("mismatched generated panels")
        return test, control, ref
    if dynamic:
        if not test.onload or control.onload or control.scripts:
            raise ValueError("unknown onload")
        css, = test.styles
        body = re.match(r"body\s*\{([^{}]+)\}", css)
        if not body:
            raise ValueError("missing body dimensions")
        test.body = dict(declarations(body[1]))
        test.styles = [css[body.end():]]
    elif any(doc.onload or doc.scripts or any("breaks" in r for r in doc.roots) for doc in (test, control)):
        raise ValueError("unexpected script or breaks")
    for doc in (test, control):
        cascade(doc, 16)
    return test, control, ref
