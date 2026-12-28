"""Numbered align-content reftests with independent, fixed block spacers."""
import re

from .flows_source import cascade
from .position_style import dimensions, px
from .reference_labels import defaults
from .reference_visual_source import Visual, item

TARGET = re.compile(r"align-content_(?:center|flex-end|flex-start|space-around|space-between|stretch)\.html")


def _read(path, url, em):
    doc = Visual(path, url)
    if doc.scripts or doc.headings or not doc.caption or doc.link:
        raise ValueError("unexpected alignment diagram")
    cascade(doc, em)
    if len(doc.roots) == 2:
        log, host = doc.roots
        if log["attrs"] != {"id": "log"} or log["children"] or log.get("text") or log["style"]:
            raise ValueError("nonempty additional item")
    else:
        host, = doc.roots
    return doc.refs, " ".join("".join(doc.caption).split()), host


def _control(host, test):
    s = host["style"]
    if (s.keys() != {"width", "height", "background"} or
            s["background"] != test["style"]["background"]):
        raise ValueError("unexpected alignment backdrop")
    width, height = px(s["width"]), px(s["height"])
    frames, top, labels = [[0, 0, width, height]], 0, []
    for node in host["children"]:
        t = node["style"]
        w, h = px(t["width"]), px(t["height"])
        if node["children"] or w > width or top + h > height:
            raise ValueError("unexpected alignment rectangle")
        if "text" in node:
            labels.append((node["text"], t))
            frames.append([0, top, w, h])
        elif t.keys() != {"width", "height"}:
            raise ValueError("unexpected spacer paint")
        top += h
    if [(n["text"], n["style"]) for n in test["children"]] != labels:
        raise ValueError("alignment labels or appearance differ")
    return frames


def _paint(host):
    def rgb(s):
        if not re.fullmatch("#[0-9a-fA-F]{6}", s["background"]):
            raise ValueError("unexpected alignment paint")
        return int(s["background"][1:], 16)
    keys = [(n["text"], rgb(n["style"]), None, (("text-align", n["style"]["text-align"]),))
            for n in host["children"] if "text" in n]
    return (rgb(host["style"]), None), keys


def collect(path, row, ref, browser):
    url, = row["urls"]
    prefix = "/css/css-flexbox/"
    if (url != prefix + path.name or ref != prefix + "reference/" + path.stem + "-ref.html"
            or any(v["metadata"] for v in row["variants"])):
        return []
    try:
        face, em = defaults(browser)
        refs, caption, test = _read(path, url, em)
        chain, other, target = _read(path.parent / ref[len(prefix):], ref, em)
        if refs != row["references"] or chain or caption != other:
            return []
        s = dict(test["style"])
        if s.pop("display") != "flex" or not s.pop("background") or not test["children"]:
            raise ValueError("expected a painted flex root")
        outer, _ = dimensions(s)
        probes = []
        children = [item(n, face, em, probes)[0] for n in test["children"]]
        if probes:
            return []
        frames = _control(target, test)
        background, keys = _paint(test)
        shell, labels = _paint(target)
        panel = dict(outer=frames[0], host=shell, items=list(zip(labels, frames[1:], strict=True)))
        return [dict(kind="reftest", name=path.name, reference=ref, comparison="fixed-control-border-boxes",
                     surface=dict(tiles=[background]), identities=[keys], tile_controls=[panel],
                     boxes=[dict(outer, children=children)], expected=[frames])]
    except (ValueError, TypeError, KeyError):
        return []
