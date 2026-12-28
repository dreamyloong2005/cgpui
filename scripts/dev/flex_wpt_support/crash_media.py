"""A source-less video has no visible controls, poster or decoded frame."""
from .crash_document import Document, program
from .position_source import declarations


def collect(path, name):
    doc = Document(path, quirks=True)
    if doc.text or doc.styles or doc.scripts or doc.stack:
        raise ValueError("unexpected video document contents")
    positions = []
    ancestors = ()
    for (tag, attrs, parents), required in zip(doc.tags, ("div", "div", "video"), strict=True):
        if tag != required or parents != ancestors or attrs.keys() - {"style"}:
            raise ValueError("expected a bare video with no media, poster or controls")
        css = dict(declarations(attrs.get("style", "")))
        if css.keys() - {"position"}:
            raise ValueError("unmodeled media styles")
        positions.append(css.get("position", "static"))
        ancestors = (*ancestors, tag)
    if positions != ["absolute", "static", "fixed"]:
        raise ValueError("missing fixed video or absolute ancestor")
    return program(name, [800, 600, "@media", "quirks", *positions, "video", "no-source", "no-controls"],
                   ["quirks", "absolute", "fixed", "default-object", "out-of-flow"])
