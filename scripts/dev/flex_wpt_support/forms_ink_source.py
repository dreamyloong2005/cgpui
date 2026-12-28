"""Send one authored tree at a time. No reference placements enter the tested document."""
from copy import deepcopy

from . import flows_ink_source
from .figure_ink_source import nodes


def _document(trees, panel, request):
    roots = deepcopy(trees)
    for node, brush in zip((n for root in roots for n in nodes(root)), panel["items"], strict=True):
        if brush.get("hidden"):
            # Keep the real indicator in layout but omit all UA decoration.
            if not node.get("checkbox_em") or "visibility:hidden" not in node["style"]:
                raise ValueError("invalid hidden control")
            continue
        if brush["fill"] is not None:
            node["image_background"] = brush["fill"]
        if "border" in brush:
            node["border_ink"] = brush["border"][1]
        if any(k in node for k in ("radio_em", "checkbox_em", "editor_em", "choice_em", "empty_button_em")):
            node["form_skin"] = True
        if "group_em" in node or any(v.get("text_anonymous") for v in node.get("children", [])):
            node["run_ink"] = brush.get("ink", 0)
    return f"panel forms {len(roots)} " + " ".join(request(t).removeprefix("layout ") for t in roots)


def overflow(case):
    panel, = case["surface"]["forms"]
    return dict(boxes=case["boxes"], backdrop=[], layers=[dict(ink=panel["items"], under=None)])


def requests(case, request):
    trees, kind = case["boxes"], case["comparison"]
    subjects, controls = case["surface"]["forms"], case["forms_controls"]
    if kind == "form-overflow":
        return flows_ink_source.requests(overflow(case), request)
    if kind == "form-toggles":
        live = [_document([tree], panel, request) for tree, panel in zip(trees, subjects, strict=True)]
        return live + [_document([panel["block"]], panel, request) for panel in controls]
    subject, = subjects
    control, = controls
    if kind == "form-fieldset-line":
        lines = [_document(trees[:1], subject, request), *map(request, trees[1:])]
        for probe in trees[1:]:
            word = request(dict(probe, measure_baseline=False)).removeprefix("layout -1 -1 ")
            lines.append("panel glyph " + word + " atlas")
        return lines
    n = len(trees)//2
    requests = []
    for roots, panel in ((trees[:n], subject), (trees[n:], control)):
        if kind == "form-range":
            requests.extend([_document(roots[:1], panel, request), *map(request, roots[1:])])
        else:
            requests.append(_document(roots, panel, request))
    return requests
