"""Separate visual requests: layout & authored paint only, no prompts or reference data."""
import re

from . import protocol
from .reference_css import COLORS


def _rgb(color):
    if color is None:
        return -1
    if re.fullmatch("#[0-9a-fA-F]{6}", color):
        return int(color[1:], 16)
    return COLORS[color]


def requests(case):
    if case["kind"] != "visual" or not case["panels"]:
        raise ValueError("expected a visual panel")
    for index, panel in enumerate(case["panels"]):
        box = case["boxes"][index]
        border = panel["border"]
        if border not in (None, "1px solid black"):
            raise ValueError("unsupported panel border")
        fields = [_rgb(panel["background"]), int(bool(border))]
        for item, child in zip(panel["items"], box["children"], strict=True):
            if item["text_align"] not in ("start", "center") or item.get("decoration") not in (None, "underline"):
                raise ValueError("unsupported panel label")
            if " " in item["label"] or bool(item["label"]) != ("text_em" in child):
                raise ValueError("expected an atomic label")
            fields.extend([_rgb(item["background"]), int(item["text_align"] == "center"),
                           int(item.get("decoration") == "underline")])
        yield "visual " + protocol.request(box).removeprefix("layout ") + " " + " ".join(map(str, fields))
