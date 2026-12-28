"""Submit a timeline and one tree. Control panels and instructions stay out of the input."""
from base64 import b64encode
from functools import lru_cache
import math

from . import protocol, visual_pixels


def times(case):
    total = case["duration"]
    if case["property"] == "height":
        return list(range(0, total * 2 + 1, 10))
    return sorted({*range(0, total + 1, 50), 1, 1001, total})


def request(case):
    prop, target = case["property"], case["target"]
    initial = "" if prop == "height" else case["box"]["children"][target-1]["style"]
    fields = [target, case["duration"], prop, initial.encode().hex() or "-", case["end"].encode().hex()]
    fields.append(protocol.request(case["box"]).removeprefix("layout "))
    fields.extend(c for pair in case["ink"] for c in pair)
    return "manual " + " ".join(map(str, [*fields, *times(case)]))


@lru_cache(maxsize=16)
def _render(host, commands):
    png, info = visual_pixels.render(host, commands)
    return b64encode(png).decode("ascii"), info


def decode(case, output, images):
    schedule = times(case)
    if case["property"] != "height":
        schedule = [-1] + schedule + [case["duration"] + 1]
    records, commands = [], {}
    for time, row in zip(schedule, output.splitlines(), strict=True):
        t, ease, sample, data = row.split(" ", 3)
        if int(t) != time or not math.isfinite(float(ease)) or not 0 <= float(ease) <= 1:
            raise ValueError("invalid manual timing")
        geometry, stream = data.split("|")
        rects = protocol.rectangles(case["box"], geometry)
        if any(min(rect[2:]) < 0 for rect in rects):
            raise ValueError("negative manual size")
        png, info = _render(tuple(rects[0]), stream)
        key = info["sha256"]
        images[key] = png
        cmd = commands.setdefault(stream, len(commands))
        records.append(dict(time=time, ease=float(ease), sample=sample, rects=rects, png=key, paint=cmd))
    return dict(frames=records, commands=list(commands))
