"""Private UTF-8 wire protocol for the native grid_wpt_test executable."""
import math
from pathlib import Path
import tempfile

from .corpus import CACHE
from . import native_session

CONTEXT = dict(em=16, rem=16, ex=8, ch=8, viewport_width=0, viewport_height=0,
               sibling_index=1, sibling_count=1, container_width=0, container_height=0)


def encode(value):
    return value.encode().hex() or "-"


def number(value):
    if not math.isfinite(value):
        raise ValueError("nonfinite number")
    return str(int(value) if isinstance(value, bool) else value)


def flatten(children):
    for child in children:
        item = child.copy()
        nested = item.pop("children", [])
        if ("template" in item or item.get("inline_anchor") or item.get("block_anchor") or item.get("canvas_lines")
                or item.get("float_host") or item.get("percent_host") or item.get("relative_host")
                or item.get("flex_host") or item.get("block_grid_host") or item.get("item_position_host")
                or item.get("control_line")):
            item["child_count"] = len(nested)
        elif nested:
            raise ValueError("nested children require a Grid or positioning host")
        yield item
        yield from flatten(nested)


def request(index, case):
    row = [str(index), case["kind"]]
    row.extend(encode(case.get(k, "")) for k in ("property", "declarations", "to", "underlying"))
    row.extend(number(case.get(k, 0)) for k in ("progress", "roundtrip", "add_from", "add_to"))
    box = case.get("context", {}).copy()
    row.extend(number(box.pop(k, v)) for k, v in CONTEXT.items())
    boxes = [box, *flatten(case.get("children", []))]
    row.append(str(len(boxes)))
    for b in boxes:
        b = b.copy()
        row.extend([encode(b.pop("declarations", "")), encode(b.pop("template", "")), str(len(b))])
        for key, value in sorted(b.items()):
            if not key.isidentifier():
                raise ValueError(f"bad field name: {key}")
            row.extend([key, encode(value) if key == "default_family" else number(value)])
    return " ".join(row) + "\n"


def responses(source, count):
    rows = source.splitlines()
    if not count or len(rows) != count:
        raise ValueError(f"expected {count} nonempty results, got {len(rows)}")
    result = []
    for i, row in enumerate(rows):
        index, status, encoded = row.split(" ")
        if str(i) != index or status not in ("ok", "error") or not encoded:
            raise ValueError(f"unexpected native result {i}: {row[:120]}")
        value = "" if encoded == "-" else bytes.fromhex(encoded).decode()
        result.append((status, value))
    return result


def run(cases):
    if not cases:
        raise ValueError("no executable native cases")
    CACHE.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
        data = Path(tmp) / "cases.txt"
        with data.open("w", encoding="ascii", newline="\n") as f:
            for index, case in enumerate(cases):
                f.write(request(index, case))
        native_session.run(data)
        report = (data.parent / "report.txt").read_text(encoding="ascii")
        return responses(report, len(cases))
