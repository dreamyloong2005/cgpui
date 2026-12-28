"""Serialize opaque source colors alongside the original CSS box tree."""
from . import panel_strokes
from . import gap_ink_source, pair_ink_source, panel_flow, row_ink_source, self_ink_source
from . import strip_nested_source, tile_ink_source, writing_ink_source


def requests(case, request):
    surface = case["surface"]
    if flow := panel_flow.mode(surface):
        return panel_flow.requests(flow, case, request)
    if "table" in surface:
        from . import table_ink_source
        return table_ink_source.requests(case, request)
    if "paired" in surface:
        return pair_ink_source.requests(case, request)
    if "writing" in surface:
        return writing_ink_source.requests(case, request)
    if "self" in surface:
        return self_ink_source.requests(case, request)
    if "nested" in surface:
        return strip_nested_source.requests(case, request)
    if surface.get("gap"):
        return gap_ink_source.requests(case, request)
    if "tiles" in surface:
        return tile_ink_source.requests(case, request)
    if "labels" in surface:
        return row_ink_source.requests(case, request)
    if strips := surface.get("strips"):
        colors = [panel_strokes.fields(s, g) for s, g in zip(surface["shells"], case["identities"], strict=True)]
    else:
        colors = [[surface["background"], -1, surface["border"], surface["ink"]]] * len(case["boxes"])
    mode = "panel strips " if strips else "panel "
    return [mode + request(tree).removeprefix("layout ") + " " + " ".join(map(str, fields))
            for tree, fields in zip(case["boxes"], colors, strict=True)]
