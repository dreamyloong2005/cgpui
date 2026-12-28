"""Static CSSOM assignment histories for grid-definition WPTs."""
from collections import defaultdict
from pathlib import Path
import re

from .boxes import text_run
from .definition_probes import PROBES
from .definition_sources import Source, Statements
from .harness_boxes import grid_style
from .parsing_cases import TRACKS, case, unsupported

AREAS = "grid-template-areas"
FIELDS = dict(zip(("gridTemplateColumns", "gridTemplateRows", "gridTemplateAreas"),
                  (*TRACKS, AREAS), strict=True))


def matches(path: Path) -> bool:
    if path.parent.name == "css-grid":
        return path.name in PROBES
    if path.parent.name == "layout-algorithm":
        return bool(re.fullmatch(r"grid-(?:flex-track-intrinsic-sizes-00[123]|"
                                 r"automatic-minimum-for-auto-(?:columns|rows)-001|"
                                 r"intrinsic-track-sizes-001)\.html", path.name))
    return path.parent.name == "grid-definition" and bool(re.fullmatch(
        r"grid-(?:inline-)?(?:support-(?:flexible-lengths|grid-template-areas|"
        r"grid-template-columns-rows|named-grid-lines|repeat)|"
        r"template-columns-rows-resolved-values)-001\.html|"
        r"grid-(?:inline-)?template-columns-rows-resolved-values-001\.tentative\.html|"
        r"grid-(?:support-repeat-002|inline-auto-repeat-001|limits-001)\.html", path.name))


def _boxes(source, target):
    root = source.ids[target]
    style = source.style(root)
    context = source.context(target)
    if style.get("position") == "relative":
        del style["position"]
    if (style.keys() - {"width", "height", "min-width", "min-height", "display", "grid",
                        "grid-auto-flow", "justify-content", "align-content", "font",
                        "background-color"} or style.get("display") not in ("grid", "inline-grid")
            or root.text.strip() or source.parents[target].attrs):
        raise ValueError("unsupported grid-definition container")
    for name in ("width", "height", "min-width", "min-height"):
        if name in style and name.replace("-", "_") not in context:
            raise ValueError("unsupported container dimensions")
    children = []
    for node in root.children:
        child = source.style(node)
        if node.children or child.keys() - {"grid-column", "grid-row"}:
            raise ValueError("unsupported grid-definition item")
        box = dict(declarations=grid_style(child, True))
        if node.text.strip():
            font = re.fullmatch(r"(\d+px)/1 Ahem", style.get("font", ""))
            if not source.ahem or not font or not re.fullmatch("[A-Z \0]+", node.text):
                raise ValueError("cannot measure non-Ahem grid-definition text")
            box.update(text_run(node.text, {"font-family": "Ahem", "font-size": font[1],
                                           "line-height": font[1]}))
        children.append(box)
    return dict(declarations=grid_style(style), context=context, children=children)


def _changes(name, args, helper):
    if name == "testGridTemplateColumnsRows":
        if not helper and len(args) in (1, 2):
            return "grid", "specified", [(key, args[0], args[-1]) for key in TRACKS]
        if helper and len(args) == 5:
            return args[0], "resolved", list(zip(TRACKS, args[1:3], args[3:5], strict=True))
    if helper and name == "testGridTemplateAreas" and len(args) == 3:
        return args[0], "computed", [(AREAS, args[1], args[2])]
    raise ValueError("unsupported grid-definition helper")


def _extract(source):
    (line, code), = source.scripts
    history = defaultdict(list)
    for n, name, args in Statements(code, line).read(source.helper):
        if name == "reset":
            target, key = args
            if target not in source.ids:
                raise ValueError("missing reset target")
            prop = FIELDS[key]
            history[target] = [(k, v) for k, v in history[target] if k != prop]
            continue
        target, mode, writes = _changes(name, args, source.helper)
        box = _boxes(source, target)
        if mode == "resolved" and "resolved-values-001" in source.path.name:
            box["track_inputs"] = [target, args[1], args[2]]
        for key, value, _ in writes:
            if not isinstance(value, str) or any(c in value for c in ";!\x1e\0"):
                raise ValueError("unsafe CSS assignment delimiter")
            if value:
                history[target].append((key, value))
            else:
                history[target] = [(k, v) for k, v in history[target] if k != key]
        # Both assignments precede both reads. Preserve each target's state
        # so that an invalid write retains the previous successful value.
        sequence = "\x1e".join(k + ":" + v for k, v in history[target])
        for key, _, expected in writes:
            if not isinstance(expected, str) and not (isinstance(expected, list) and expected):
                raise ValueError("missing CSSOM expectation")
            yield case(n, "assigned", **box, property=key, expected=expected,
                       to=sequence, underlying=mode)


def cases(path: Path) -> list[dict]:
    try:
        if path.name == "grid-limits-001.html":
            from .definition_limits import extract
            return list(extract(path))
        if path.parent.name == "css-grid":
            from .definition_probes import extract
            return list(extract(path)) or [unsupported(1, "no CSSOM probes")]
        if path.name.endswith(".tentative.html"):
            from .definition_tentative import extract
            return list(extract(Source(path), _boxes)) or [unsupported(1, "no tentative assertions")]
        if path.parent.name == "layout-algorithm":
            if path.name.startswith("grid-automatic-minimum-"):
                from .definition_minima import minima
                return list(minima(path)) or [unsupported(1, "no automatic minimum assertions")]
            from .definition_tracks import Tracks, extract
            return list(extract(Tracks(path))) or [unsupported(1, "no track assertions")]
        return list(_extract(Source(path))) or [unsupported(1, "no grid-definition assertions")]
    except (OSError, ValueError, KeyError, TypeError, IndexError) as exc:
        return [unsupported(1, f"unrecognized grid-definition fixture: {exc}")]
