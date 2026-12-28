"""Prove caption-only differences with independent full-page control renders.

Source pins select the two reviewed programs, not a set of accepted failures.
Require a byte-for-byte reproducible failed comparison and account for every
paint command. Do not modify the requests, expectations or raw WPT results.
"""
from hashlib import sha256
import re
import struct

from . import evaluate, first_text, glyph_paint, model_stale, protocol
from .parsing_cases import case

SUBGRID = "subgrid/subgrid-item-with-margin-left-auto.html"
SQUARE = "../reference/ref-filled-green-100px-square.xht"
CAPTION_HASHES = (
    "392fe36fb6a27cc5033020a55795aabe87394cd1c817d5ff4fbc514e74374042",
    "b7d98bb3f8b7b70e8f76f0b7e99566bc09ca5e5cbae1cef571d7843be87da4f0",
)
EDIT = "grid-model/grid-layout-stale-002.html"
STATIC = "grid-model/reference/grid-layout-stale-002-ref.html"
SPEC = "https://www.w3.org/TR/css-grid-2/#"


def _caption_pair(grid, family):
    # Independent input check: in these pinned documents the Grid is 100px,
    # with eight space-separated X's in 25px/1 Ahem, all green on green.
    fill = dict(fill_r=0, fill_g=128, fill_b=0)
    text = dict(declarations="", min_content=25, max_content=375, space_width=25, line_height=25,
                vertical=False, vertical_rl=False, sideways=False, glyph_r=0, glyph_g=128, glyph_b=0,
                **fill, **{f"word_{i}": 25 for i in range(8)})
    child = dict(declarations=";margin-left:auto", template="display:grid;grid-template-columns:subgrid",
                 children=[text])
    diagram = dict(width=100, template="display:grid", children=[child])
    square = dict(width=100, height=100, **fill)
    pages = []
    for name, digest, body in zip((SUBGRID, SQUARE), CAPTION_HASHES, (diagram, square), strict=True):
        raw = (grid / name).read_bytes()
        if sha256(raw).hexdigest() != digest or not family:
            raise ValueError("unreviewed caption document")
        source = raw.decode()
        paragraph, = re.findall("<p>(.*?)</p>", source)
        runs = first_text._runs((part, i == 1, None)
                                for i, part in enumerate(re.split("</?strong>", paragraph)))
        ctx = dict(margin_top=16, margin_bottom=16, caption_runs=len(runs), default_family=family)
        if name == SUBGRID:
            ctx.update(em=25)
        pages.append(case(source.count("\n", 0, source.index("<p>")) + 1, "reftest",
                          property="model-caption", context=ctx, children=runs + [body]))
    return pages[0] | dict(reference=SQUARE, reference_case=pages[1])


def _control(body, caption):
    context = body["context"] | dict(caption_runs=caption["context"]["caption_runs"])
    return body | dict(context=context, children=caption["children"][:-1] + body["children"][-1:])


def _plan(grid, record):
    if record["file"] == EDIT:
        row = model_stale.pair(grid, EDIT, STATIC)
        target = row["reference_case"]
        if (row["underlying"] != target["underlying"] or row["to"] != "\tX"
                or not row["context"]["design_mode"] or not row["context"]["insert_div"]):
            raise ValueError("unreviewed editing sequence")
        return [row, target, target | dict(underlying=row["to"][-1] + target["underlying"])], _editing
    row = _caption_pair(grid, record["context"]["default_family"])
    target = row["reference_case"]
    return [row, target, _control(target, row), _control(row, target)], _square


def _parts(value, words):
    # The original glyph renderer already checked every mask and composited
    # it. Also require black labels in source order, before any solid ink.
    tokens = value.split()
    pos = bottom = 0
    for word in words:
        tag, label, count = tokens[pos:pos+3]
        if tag != "G" or bytes.fromhex(label) != word or not 0 < int(count) <= 256:
            raise ValueError("unexpected label")
        pos += 3
        for _ in range(int(count)):
            x, y, w, h = map(int, tokens[pos:pos+4])
            if min(x, y) < 0 or x+w > 800 or y+h > 600 or tokens[pos+4:pos+7] != ["0"] * 3:
                raise ValueError("unexpected glyph bounds or color")
            bottom = max(bottom, y+h)
            pos += 8
    return tokens[:pos], bottom, [list(map(float, tokens[i:i+7])) for i in range(pos, len(tokens), 7)]


def _labels(row):
    for run in row["children"][:-1]:
        yield bytes(run[f"text_char_{i}"] for i in range(sum(k.startswith("text_char_") for k in run)))


def _offset(top, dy):
    # Same binary32 addition and nine significant wire digits as paint_commands.
    def f32(n):
        return struct.unpack("f", struct.pack("f", n))[0]
    return float(format(f32(f32(top) + dy), ".9g"))


def _square(queries, values):
    row, target, plain, alternate = queries
    a, b, c, d = values
    # Cross the two captions with both bodies. No clipping, text removal,
    # per-pixel tolerances or changes to the original reference comparison.
    for left, right, ink, ref in ((row, plain, a, c), (alternate, target, d, b)):
        comparison = glyph_paint.compare(left | dict(reference_case=right), ink, [("ok", ref)])
        if comparison["status"] != "passed" or comparison.get("differing_pixels") != 0:
            return
    la, ba, grid = _parts(a, _labels(row))
    lb, bb, block = _parts(b, _labels(target))
    if (_parts(c, _labels(plain)) != (la, ba, block)
            or _parts(d, _labels(alternate)) != (lb, bb, grid) or la == lb):
        return
    [rect] = block
    top = rect[1]
    if not max(ba, bb) <= top <= 500 or rect != [8, top, 100, 100, 0, 128, 0]:
        return
    # Two 25px glyphs plus one 25px space fit; three glyphs need 125px.
    words = [[x, _offset(top, y), 25, 25, 0, 128, 0] for y in range(0, 100, 25) for x in (8, 58)]
    if grid == [rect, *words]:
        return dict(rule="reference-caption", spec=SPEC + "auto-margins", green_square=rect[:4],
                    ahem_boxes=len(words), control_differing_pixels=[0, 0],
                    reference_extra_text="and no red")


def _editing(queries, values):
    row, target, static = queries
    event, ref, control = values
    trace, _, paint = event.partition("|")
    if (trace != "D-FtTxiX" or control != "|" + paint or not ref.startswith("|")
            or control == ref or target["to"] or static["to"]):
        return
    if (_parts(paint, static["underlying"].encode().split())[2]
            or _parts(ref[1:], target["underlying"].encode().split())[2]):
        return
    # Document::flush verifies no items or tracks and 784x0 after each
    # mutation/key pair. Only the sibling paragraph is allowed to paint.
    return dict(rule="completed-input-caption", spec=SPEC + "implicit-grids",
                event_trace=trace, inserted_text=row["to"][-1], static_paint_identical=True,
                command_sha256=sha256(paint.encode()).hexdigest())


def verify(grid, checks):
    """Return evidence keyed by check id only for fully reproduced discrepancies."""
    plans, requests = [], []
    for c in checks:
        if (c.get("file") not in (SUBGRID, EDIT) or c.get("kind") != "reftest"
                or c.get("status") != "failed" or not c.get("differing_pixels") or "error" in c):
            continue
        try:
            queries, prove = _plan(grid, c)
            if not all(c.get(k) == v for k, v in queries[0].items()):
                continue
            plans.append((c, queries, prove, len(requests)))
            requests.extend(queries)
        except (KeyError, ValueError, TypeError, OSError):
            continue
    evidence = {}
    answers = protocol.run(requests) if requests else []
    if len(answers) != len(requests):
        return {}
    for c, queries, prove, start in plans:
        batch = answers[start:start+len(queries)]
        if any(status != "ok" for status, _ in batch):
            continue
        try:
            replay = evaluate.compare(queries[0], batch[0], batch[1:2])
            if (replay.get("comparison") != "1x native glyph coverage"
                    or c != queries[0] | dict(file=c["file"], id=c["id"]) | replay):
                continue
            if result := prove(queries, [value for _, value in batch]):
                evidence[c["id"]] = result | dict(reference=c["reference"],
                                                   reference_line=c["reference_case"]["line"])
        except (IndexError, KeyError, OverflowError, TypeError, ValueError):
            continue
    return evidence
