"""Construct the test and independent reference for a single Grid diagram."""
from . import diagram, external_hosts, glyph_paint, images, lanes_diagram, lanes_intrinsic, orthogonal_frames
from . import pixels, protocol, reference, reference_labels, reftest_hosts, titled_grid, viewport
from .reftest_header import caption


def build(test, styles, ref, ref_styles, name, flush=False, *, lanes=False):
    if not lanes and titled_grid.matches(test, styles):
        return titled_grid.pair(test, styles, ref, ref_styles, name, flush)
    header, start = caption(test, styles)
    ref_header, first = caption(ref, ref_styles)
    if header != ref_header:
        raise ValueError("different explanatory paragraphs")
    if not lanes and name == external_hosts.BREAK:
        return external_hosts.split(test, styles, start, ref, ref_styles, first, name, flush)
    styles, ref_styles = diagram.paired_margins(styles, start, ref_styles, first, flush)
    if not lanes and orthogonal_frames.matches(test, styles, start):
        return orthogonal_frames.pair(test, styles, start, ref, ref_styles, first, name)
    if not lanes and name == external_hosts.QUIRKS:
        result, layers = external_hosts.clip(test, styles, start), []
    else:
        result, layers = reftest_hosts.request(test, styles, start, flush, lanes)
    result.update(reference=name, backdrop=layers)
    if glyph_paint.has_labels(result):
        ref_styles = reference_labels.normalize(ref, ref_styles, first, flush)
        if lanes:
            ref_styles = lanes_intrinsic.baseline_reference(ref, ref_styles, first)
    display = ref_styles[first].get("display")
    if (display in ("grid", "inline-grid", "grid-lanes", "inline-grid-lanes")
            or (result.get("property") == "flex-diagram" and display == "flex")):
        # Compare independent native grids (e.g. absolute vs normal placement).
        target = (lanes_diagram.match_request(ref, ref_styles, first, flush) if lanes else
                  reftest_hosts.target(ref, ref_styles, first, flush))
        if protocol.request(0, target) == protocol.request(0, result) and not layers:
            raise ValueError("indistinguishable native Grid requests")
        result.update(reference_case=target)
    else:
        if glyph_paint.has_labels(result):
            raise ValueError("native labels require a native paint reference")
        if first == len(ref) - 1 and "image" in ref[first]:
            expected = images.reference(ref[first], ref_styles[first])
        elif any("image" in n for n in ref):
            raise ValueError("unsupported reference with embedded images")
        elif flush and not first and not start and ref_styles[0].get("position") == "absolute":
            expected = viewport.rectangles(ref, ref_styles)
        else:
            expected = reference.rectangles(ref, ref_styles, flush=flush)
        if not pixels.compare([], expected)["differing_pixels"]:
            raise ValueError("blank or offscreen diagram reference")
        result.update(expected_rectangles=expected)
    return result
