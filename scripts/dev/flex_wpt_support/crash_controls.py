"""Strict parsing for controls, overflowing scrollports and orthogonal span moves."""
import re

from .crash_source import CrashSource, styles
from .position_source import declarations

CONTROLS = {"button-column-wrap-crash.html", "orthogonal-flex-item-crash.html",
            "position-relative-with-scrollable-with-abspos-crash.html"}


class Controls(CrashSource):
    def __init__(self, path):
        self.button = self.ahem = self.body = False
        self.implicit = path.name == "button-column-wrap-crash.html"
        super().__init__(path)
        styles(self)
        root, = self.roots
        if self.button:
            _button(root)
        elif self.body:
            _move(self, root)
        else:
            _scroll(root)
        if self.scripts and not self.body:
            raise ValueError("unrecognized control script")

    def handle_starttag(self, tag, attrs):
        if tag == "button" and not self.roots and not self.button:
            self.button = True
            tag = "div"
        elif tag == "link" and dict(attrs) == {"rel": "stylesheet", "type": "text/css", "href": "/fonts/ahem.css"}:
            self.ahem = True
            return
        elif tag == "body" and self.ahem and not self.roots and dict(attrs).keys() == {"style"}:
            self.body = dict(declarations(dict(attrs)["style"]))
            return
        elif tag == "span" and self.body and len(self.stack) == 2 and attrs == [("id", "target")]:
            super().handle_starttag("div", attrs)
            self.stack[-1]["span"] = True
            return
        if self.body and tag == "div" and len(self.stack) == 1:
            root = self.stack[0]
            if "prefix" in root:
                raise ValueError("extra orthogonal item")
            root["prefix"], root["text"] = root["text"], ""
        super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag == "span" and self.stack and self.stack[-1].get("span"):
            return super().handle_endtag("div")
        if tag == "div" and self.stack and self.stack[-1].get("span"):
            raise ValueError("unmatched span")
        super().handle_endtag(tag)

    def close(self):
        super().close()
        if self.implicit:
            self.stack.clear()  # HTML closes the unterminated boxes at EOF.


def _button(root):
    block, = root["children"]
    inner, = block["children"]
    if (root["style"] != {"flex-flow": "column wrap"} or block["style"].keys() != {"width"}
            or not re.fullmatch(r"\d+%", block["style"]["width"]) or inner["children"]
            or inner["style"].keys() != {"display", "min-width"} or inner["style"]["display"] != "flow-root"
            or any(n["text"].strip() for n in (root, block, inner))):
        raise ValueError("unexpected button contents")
    # A solitary empty flow-root has no children or collapsing margins.
    inner["style"].pop("display")
    root.update(host=["@button"], control=True)


def _scroll(root):
    item, = root["children"]
    if root["style"] != {"display": "flex"}:
        raise ValueError("unexpected scroll root")
    frame, = item["children"]
    scroller, = frame["children"]
    run, positioned = scroller["children"]
    if (item["style"] or frame["style"].keys() != {"position", "width"} or
            frame["style"]["position"] != "relative" or scroller["style"] != {"overflow": "auto"} or
            not run["text"].strip() or " " in run["text"].strip() or run["style"] or
            positioned["style"] != {"position": "absolute"} or positioned["children"]):
        raise ValueError("expected an overflowing line followed by an absolute box")
    scroller.update(host=["@scroll-auto"])
    run.update(host=["@unbreakable"])


def _move(doc, root):
    item, = root["children"]
    target, = item["children"]
    script, = doc.scripts
    if ("".join(script.split()) != "document.body.offsetTop;consttarget=document.getElementById('target');"
            "target.parentElement.appendChild(target);" or not target.get("span") or target["children"]
            or target["text"].strip() or not root["prefix"].strip() or root["text"].strip() or not item["text"].strip()
            or doc.body.keys() != {"width", "height", "font"} or root["style"] != {
                "display": "flex", "writing-mode": "vertical-rl"} or
            item["style"] != {"min-height": "0", "writing-mode": "horizontal-tb"}):
        raise ValueError("unrecognized orthogonal span mutation")
    em, = re.fullmatch(r"(\d+)px/1 Ahem", doc.body["font"]).groups()
    root.update(available=[doc.body[k].removesuffix("px") for k in ("width", "height")],
                host=["@orthogonal", em])
    item["host"] = ["@move-first", em]
    target["host"] = ["@span"]
