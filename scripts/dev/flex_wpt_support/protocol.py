"""Input-only transport. Assertions and reference images never go to CGPUI."""
import math
import os
from pathlib import Path
import subprocess
import tempfile

from .corpus import CACHE, ROOT
from .box_request import _number, request
from . import diagram_source, relayout_requests


def requests(case):
    if case.get("paint_flows"):
        from . import flows_ink_source
        return flows_ink_source.requests(case, request)
    if case.get("diagram"):
        return diagram_source.requests(case, request)
    if case.get("paint_position"):
        from . import position_ink
        return position_ink.requests(case, request)
    if case.get("surface"):
        from . import panel_palette
        return panel_palette.requests(case, request)
    if case["kind"] == "stack":
        from . import flow_stack
        return flow_stack.requests(case, request)
    if case["kind"] == "runs":
        from . import anonymous
        return [anonymous.request(case)]
    if case["kind"] == "paint":
        from . import square_paint
        return square_paint.requests(case, request)
    if case["kind"] == "print":
        mode = "image" if case["comparison"] == "nonblank-image-pages" else "solid " + _number(case["ink"])
        params = " ".join(map(_number, [*case["sheet"], case["index"]]))
        return [f"print {mode} {params} " + request(case["box"]).removeprefix("layout ")]
    if case["kind"] == "scroll":
        from . import geometry_scroll
        return geometry_scroll.requests(case, request, _number)
    if case["kind"] == "hit":
        return ["hit " + _number(case["x"]) + " " + _number(case["y"]) + " " +
                request(case["box"]).removeprefix("layout ")]
    if case["kind"] == "css":
        return ["css " + case["request"]]
    if case["kind"] == "crash":
        return ["crash " + item for item in case["requests"]]
    if "before" in case:
        return relayout_requests.requests(case, request)
    return [request(box) for box in case["boxes"]]


def _count(box):
    return 1 + sum(map(_count, box.get("children", [])))


def rectangles(box, answer):
    values = list(map(float, answer.split()))
    if len(values) != 4 * _count(box) or not all(map(math.isfinite, values)):
        raise ValueError("missing, extra or non-finite CGPUI rectangle")
    return [values[i:i + 4] for i in range(0, len(values), 4)]


def responses(text, expected):
    rows = text.splitlines()
    if not expected or len(rows) != expected:
        raise ValueError(f"expected {expected} native results, got {len(rows)}")
    answers = []
    for index, line in enumerate(rows):
        i, status, value = line.split(" ")
        if i != str(index) or status not in ("ok", "error") or not value:
            raise ValueError(f"invalid native response {index}: {line[:160]}")
        answers.append((status, "" if value == "-" else bytes.fromhex(value).decode()))
    return answers


def run(lines):
    if not lines or any("\n" in line or "\r" in line for line in lines):
        raise ValueError("expected nonempty single-line native queries")
    CACHE.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=CACHE, prefix="native-") as tmp:
        data = Path(tmp) / "requests.txt"
        data.write_text("".join(f"{i} {line}\n" for i, line in enumerate(lines)), encoding="ascii")
        command = (["pwsh", "-NoProfile", "-File", "scripts/dev/test.ps1"]
                   if os.name == "nt" else ["bash", "scripts/dev/test.sh"])
        subprocess.run(command + ["-p", "tests/ui", "flex_wpt_test"], cwd=ROOT,
                       env={**os.environ, "CGPUI_FLEX_WPT": str(data)}, check=True, timeout=1800)
        return responses((data.parent / "report.txt").read_text(encoding="ascii"), len(lines))
