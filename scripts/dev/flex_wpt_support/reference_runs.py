"""Generated items versus explicit siblings and whitespace-preserving control runs."""
import re

from .geometry_text import _characters
from .generated_ink_source import describe
from .reference_alignment_source import geometry, run
from .reference_labels import defaults
from .reference_run_controls import compare
from .reference_run_source import Runs
from .reference_source import local_pair

TARGET = re.compile(r"flexbox-(?:with-pseudo-elements-00[123]\.html|whitespace-handling-00(?:1[ab]|2)\.xhtml)"
                    r"|whitespace-in-flexitem-001\.html")
__all__ = ["TARGET", "collect", "compare"]


def _text(child, face, em, preserve):
    fields = run(child, face, em)
    if child.get("bold"):
        fields["label_bold"] = True
    if preserve:
        fields = {k: v for k, v in fields.items() if not k.startswith("text_char_")}
        fields.update(_characters("text_char_", child["text"]))
    return fields


def _build(test, target, face, em):
    test.resolve(em)
    target.resolve(em)
    boxes, plans, probes = [], [], []
    for host, other in zip(test.roots, target.roots, strict=True):
        s, r = host["style"], other["style"]
        if (s["display"] != "flex" or any(s.get(key) != r.get(key) for key in (
                "margin-bottom", "border", "background")) or not host["children"]):
            raise ValueError("mismatched run panels")
        preserve = s.get("white-space") == "pre"
        if s.get("white-space") != r.get("white-space") and (
                not preserve or "white-space" in r or any(c["tag"] == "anonymous" for c in host["children"])):
            raise ValueError("different whitespace handling for visible text")
        box = geometry({k: v for k, v in s.items() if k != "white-space"}, child=False)
        box.update(available_width=test.available, children=[])
        if preserve:
            for index, raw in host.get("gaps", {}).items():
                box.update({f"pre_gap_{index}_{i}": ord(c) for i, c in enumerate(raw)})
        items = []
        for a, b in zip(host["children"], other["children"], strict=True):
            actual, control = a["style"], dict(b["style"])
            if (a.get("text") != b.get("text") or a.get("image") != b.get("image") or
                    actual.get("background") != control.get("background")):
                raise ValueError("different run identities")
            if a.get("bold") != b.get("bold"):
                raise ValueError("different font weights")
            if control.get("flex") == actual.get("flex") == "none":
                del control["flex"]
            if control.keys() - {"content", "align-self", "order", "height", "width", "background",
                                 "margin-left", "display"}:
                raise ValueError("unsupported inline control")
            fields = geometry(actual)
            if a.get("table"):
                fields["pseudo_" + a["table"].removeprefix("table-")] = True
            if "image" in a:
                fields.update(a["image"])
            if a.get("text"):
                fields.update(_text(a, face, em, preserve))
                if a["tag"] == "anonymous":
                    fields["text_anonymous"] = True
                    if preserve:
                        fields["text_pre"] = True
                control["probe"] = len(probes)
                probes.append(dict(measure_text=True, text_label=True, **_text(b, face, em, preserve)))
            box["children"].append(fields)
            items.append(control)
        boxes.append(box)
        plans.append(dict(style=r, available=target.available, items=items))
    return dict(comparison="generated-run-controls", boxes=boxes+probes, expected=plans,
                surface=dict(generated=describe(test)), generated_controls=describe(target))


def collect(path, row, ref, browser):
    try:
        pair = local_pair(path, row, ref, Runs)
        case = _build(*pair, *defaults(browser))
        return [dict(case, kind="reftest", name=path.name, reference=ref)]
    except (ValueError, TypeError, KeyError, IndexError):
        return []
