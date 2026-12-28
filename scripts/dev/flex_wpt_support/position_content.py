"""Inert div/text sources with local body declarations. No script evaluation."""
import re

from . import position_history, position_offscreen
from .position_source import Source, cascade


class Content(Source):
    def handle_data(self, data):
        if not self.section and self.stack and data.strip():
            element = self.stack[-1]
            if element["children"] or "text" in element:
                raise ValueError("unexpected mixed positioned content")
            element["text"] = data.strip()
        else:
            super().handle_data(data)


def read(path, url):
    doc = Content(path, url)
    # Give authored body selectors a distinct node, including body > div.
    if "position-body" in path.read_text(encoding="utf8"):
        raise ValueError("reserved body selector")
    doc.styles = [re.sub(r"\bbody\b", "#position-body", rules) for rules in doc.styles]
    host = dict(tag="body", attrs={"id": "position-body"}, children=doc.roots)
    doc.roots = [host]
    cascade(doc)
    doc.body, doc.roots = host["style"], host["children"]
    return doc


def blank(path):
    raw = path.read_text(encoding="utf-8-sig")
    source = re.sub(r"<!--.*?-->", "", raw, flags=re.S)
    if not re.fullmatch(r"\s*<!doctype\s+html>\s*<title>[^<]*</title>\s*", source, flags=re.I):
        raise ValueError("expected an empty reference viewport")


def collect(path, url, target, ref):
    test = read(path, url)
    if test.refs != [[ref, "=="]]:
        raise ValueError("mismatched positioned document")
    if ref == "/css/reference/blank.html":
        blank(target)
        return position_offscreen.inline(test)
    control = read(target, ref)
    if control.refs or test.caption != control.caption:
        raise ValueError("unexpected positioned control")
    adapter = position_history.history if test.scripts else position_offscreen.atomic
    return adapter(test, control)
