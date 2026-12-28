"""Preserve upstream instructions for tests that require a human verdict."""
from html import unescape
import re


def _text(source, tag):
    match = re.search(rf"<{tag}>(.*?)</{tag}>", source, flags=re.S)
    if not match:
        raise ValueError(f"missing WPT {tag} text")
    text = re.sub(r"<br\s*/?>", " ", match[1])
    text = re.sub(r"</?em>", "", text)
    if "<" in text or not text.strip():
        raise ValueError("unexpected markup in WPT review instructions")
    return " ".join(unescape(text).split())


def review(name, kind, raw):
    source = raw.decode("utf-8-sig")
    if kind == "visual":
        mode, tag = "visual", "p"
    elif name.startswith("interactive/flexbox_interactive_break-"):
        mode, tag = "paged", "div" if name.endswith("break-natural.html") else "h4"
    elif name.startswith("interactive/") and "-transitions" in name:
        mode, tag = "hover-transition", "p"
    elif name == "css-flexbox-height-animation-stretch.html":
        mode, tag = "continuous-animation", "p"
    else:
        raise ValueError("unclassified human-review WPT")
    return dict(mode=mode, title=_text(source, "title"), instructions=_text(source, tag),
                human_verdict=None)
