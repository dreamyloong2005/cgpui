"""A literal contain-intrinsic-size update between two animation frames."""
from hashlib import sha256
import re

from . import external_assets
from .reftest_header import DiagramFixture, stylesheet

NAME = "grid-lanes/intrinsic-sizing/grid-lanes-contain-intrinsic-size-011.html"
_HELPER = "common/reftest-wait.js"
_PROGRAM = re.compile(r"""
function changeStyle\(\) \{
  document\.getElementById\("target"\)\.style = "contain-intrinsic-size: ([0-9]+px) ([0-9]+px);";
  requestAnimationFrame\(takeScreenshot\);
\}

onload = \(\) => requestAnimationFrame\(\(\) => requestAnimationFrame\(changeStyle\)\);

""")


class _Document(DiagramFixture):
    seen = 0

    def handle_starttag(self, tag, attrs):
        if any(k.startswith("on") for k, _ in attrs) or self.seen == 2:
            raise ValueError("unsupported event or markup after containment program")
        if tag == "script":
            if self.stack:
                raise ValueError("nested containment script")
            if not self.seen:
                if attrs != [("src", "/" + _HELPER)] or self.nodes or self.css:
                    raise ValueError("unexpected containment reftest helper")
                attrs = []  # Checked separately, never executed or sent to Chromium.
            elif attrs:
                raise ValueError("expected an inline containment script")
            self.seen += 1
        super().handle_starttag(tag, attrs)


def source(path, grid):
    helper = grid.parents[1] / _HELPER
    if (path.relative_to(grid).as_posix() != NAME or not helper.is_file() or helper.is_symlink() or
            sha256(helper.read_bytes()).hexdigest() != external_assets.SCRIPTS[_HELPER]):
        raise ValueError("untrusted containment reftest helper")
    doc = _Document(path, grid)
    if (doc.stack or doc.loose_text or doc.special or doc.seen != 2 or len(doc.scripts) != 1
            or doc.document_attrs != {"html": {"class": "reftest-wait"}} or len(doc.nodes) != 2
            or len(doc.css) != 1 or not (change := _PROGRAM.fullmatch(doc.scripts[0]))):
        raise ValueError("unsupported containment mutation")
    for i, (node, name) in enumerate(zip(doc.nodes, ("border", "target"), strict=True)):
        if (node["tag"] != "div" or node["parent"] != i-1 or node["attrs"] != {"id": name}
                or node["text"].strip()):
            raise ValueError("unexpected containment mutation target")
    css = stylesheet(doc.css)
    # The inline replacement wins for both axes and removal of the wait
    # class cannot change the cascade. Reject additional selectors.
    if not re.fullmatch(r"\s*#border\s*\{[\w :;\n-]*\}\s*#border > div\s*\{[\w :;\n-]*\}\s*", css):
        raise ValueError("ambiguous containment mutation cascade")
    doc.nodes[-1]["resize_containment"] = change.groups()
    return dict(selector="*", nodes=doc.nodes, css=css, images=[], check_wrapper=True)
