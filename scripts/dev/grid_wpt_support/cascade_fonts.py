"""Keep the document's default font family for native diagram labels."""
import re

from .reference import SPACE


def attach(fixtures, response):
    # 'font-family' equal to the UA default is omitted from every style
    # diff. Preserve it separately from author styles. The renderer still
    # owns font matching, shaping, advances, glyph raster and paint.
    family, results = response
    if family.startswith('"') and family.endswith('"'):
        family = family[1:-1]
    if (not family.strip() or len(family.encode()) > 256 or
            re.search(r'[\x00-\x1f"\\,]', family)):
        raise ValueError("expected a single CSS default font family")
    for fixture, styles in zip(fixtures, results, strict=True):
        if styles is None or not fixture.get("check_wrapper"):
            continue
        for node, style in zip(fixture["nodes"], styles, strict=True):
            node.pop("default_family", None)
            # NBSP establishes a line box even though it has no ink.
            if "font-family" not in style and node.get("text", "").strip(SPACE):
                node["default_family"] = family
    return results
