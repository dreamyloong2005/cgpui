"""Extract one paused linear track animation, without asking CSSOM to sample it."""
import re

from .reftest_edges import Document
from .reftest_header import stylesheet

PATH = re.compile(r"(?:grid-lanes/)?animation/grid-template-(?:columns|rows)-001\.html")
FRAMES = re.compile(
    r"\s*@keyframes anim\s*\{\s*from\s*\{\s*(grid-template-(?:columns|rows)):\s*(\d+px 1fr);\s*\}"
    r"\s*to\s*\{\s*\1:\s*(\d+px 1fr);\s*\}\s*\}\s*")
TIMING = re.compile(r"animation:\s*anim ([1-9]\d*)s -(\d+)s paused linear;")
WAIT = re.compile(r"\s*requestAnimationFrame\(\(\) => \{\s*document\.documentElement\.classList"
                  r"\.remove\('reftest-wait'\);\s*\}\);\s*")


def source(path, grid):
    doc = Document(path, grid)
    if (doc.stack or doc.loose_text or doc.special or doc.scripts_seen != 1 or len(doc.scripts) != 1
            or not WAIT.fullmatch(doc.scripts[0])
            or doc.document_attrs != {"html": {"class": "reftest-wait"}, "body": {}}
            or len(doc.css) != 1 or len(doc.nodes) != 3):
        raise ValueError("unsupported animation timeline or program")
    css, = doc.css
    if not (frames := FRAMES.match(css)):
        raise ValueError("expected two literal track keyframes")
    key, start, end = frames.groups()
    css = css[frames.end():]
    if not (timing := TIMING.search(css)) or css.count("animation") != 1:
        raise ValueError("missing paused linear animation")
    progress = int(timing[2])/int(timing[1])
    css = TIMING.sub(f"{key}: {start};", css)
    root, *labels = doc.nodes
    name = "grid-lanes" if path.parent.parent.name == "grid-lanes" else "grid"
    if (root["tag"] != "div" or root["attrs"] != {"class": name} or root["text"].strip()
            or any(n["parent"] != 0 or n["tag"] != "span" or n["attrs"] or not n["text"] for n in labels)
            or not re.fullmatch(r"\."+name+r"\s*\{[^{}!@\\]+\}\s*span\s*\{[^{}!@\\]+\}\s*", css)
            or not 0 < progress < 1 or css.count(key) != 1 or start == end):
        raise ValueError("ambiguous paused track animation")
    return dict(selector="*", nodes=doc.nodes, css=stylesheet([css]), images=[], check_wrapper=True,
                track_animation=(key, start, end, progress))


def request(nodes, styles, ref, ref_styles, name, animation, flush, lanes, build):
    key, start, end, progress = animation
    if styles[0].get(key) != start or any("image" in n for n in nodes+ref):
        raise ValueError("lost initial keyframe")
    row = build(nodes, styles, ref, ref_styles, name, flush, lanes=lanes)
    if (not row.get("reference_case") or row["property"] or len(row["children"]) != 2 or
            not all(c.get("paint_label") for c in row["children"])):
        raise ValueError("expected a pair of labelled native frames")
    row.update(property="paused-tracks", to=row["declarations"]+";"+key+":"+end, progress=progress)
    return row
