"""Independent Flexbox positioning reftests; no browser geometry or preset answers."""
from pathlib import Path

from . import position_content, position_history, position_legacy
from .position_floats import floats
from .position_ink import compare_paint
from .position_outer import outer_panels
from .position_pairs import equivalent_sources
from .position_panels import blocks, panels
from .position_pixels import compare
from .position_source import Source, cascade, mutate

__all__ = ["collect", "compare", "compare_paint"]
_PREFIX = "/css/css-flexbox/"


def _read(path, url):
    diagram = Source(path, url)
    cascade(diagram)
    return diagram


def _case(path, row, name):
    url, = row["urls"]
    if url != _PREFIX + name or any(v["metadata"] for v in row["variants"]):
        raise ValueError("unexpected position URL or metadata")
    (ref, relation), = row["references"]
    if (relation != "==" or ".." in ref or
            not ref.startswith((_PREFIX, "/css/reference/"))):
        raise ValueError("expected a pinned same-origin equality reference")
    target = path.parents[url.count("/") - 1] / ref.lstrip("/")
    if name == "webkit-box-vertical-writing-mode.html":
        data = position_legacy.vertical(path, url, target, ref)
        return dict(kind="position", name=name, reference=ref, paint_position=True, **data)
    if name in ("abspos/flexbox_inline-abspos.html", "abspos/flexbox_absolute-atomic.html",
                "abspos/position-absolute-005.html"):
        data = position_content.collect(path, url, target, ref)
        return dict(kind="position", name=name, reference=ref, paint_position=True, **data)
    test = _read(path, url)
    reference = _read(target, ref)
    if test.refs != row["references"] or reference.refs or reference.scripts:
        raise ValueError("unexpected match relationship")
    if bool(test.scripts) != (name == "abspos/dynamic-align-self-001.html"):
        raise ValueError("unexpected or missing positioning script")
    if "".join(test.caption).strip() != "".join(reference.caption).strip():
        raise ValueError("positioned captions differ")
    if "safe-outer-cb" in name:
        data = outer_panels(test, reference)
    elif ("align-self-safe-" in name or name.startswith("alignment/flow-start-") or
            name == "flexbox-safe-overflow-position-001.html"):
        data = equivalent_sources(test, reference)
    elif name.startswith("abspos/flex-abspos-staticpos-"):
        data = floats(test, reference)
    else:
        data = position_legacy.overlap(test) if name == "flexbox-safe-overflow-position-006.html" else panels(test)
        if test.scripts:
            mutate(test)
            data = dict(panels(test), before=data["boxes"])
        data.update(expected=blocks(reference), comparison="caption-relative-solid-rgb")
    return dict(kind="position", name=name, reference=ref, paint_position=True, **data)

def collect(path: Path, row: dict) -> list[dict]:
    if row["type"] != "reftest":
        return []
    if path.parent.name in ("abspos", "alignment"):
        name = path.parent.name + "/" + path.name
    elif path.parent.name == "css-flexbox" and (
            path.stem.startswith("flexbox-safe-overflow-position-") or
            path.name in ("justify-content-sideways-001.html", "webkit-box-vertical-writing-mode.html")):
        name = path.name
    else:
        return []
    try:
        case = _case(path, row, name)
        if case["comparison"] == "positioned-scroll-reflow":
            return [case, position_history.scroll(case)]
        return [case]
    except (ValueError, TypeError, KeyError, OSError) as exc:
        return [dict(kind="unsupported", name=name, reason=f"position: {exc}")]
