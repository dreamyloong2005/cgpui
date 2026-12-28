"""Strict reader for the raw successful-frame lab_charts_transfer protocol."""
from math import isfinite
import re

if __package__:
    from .chart_pairs import metric
else:
    from chart_pairs import metric

MODES = ("idle", "replay", "history", "history_replay", "full", "compact")
SURFACES = {("dx12", "win32"), ("vulkan", "win32"), ("vulkan", "x11"),
            ("vulkan", "wayland"), ("metal", "cocoa")}
COUNTERS = ("commands", "batches", "draws", "requested", "images", "glyphs")
PHASES = ("elapsed", "update", "build", "layout", "paint", "submit", "renderer", "acquire", "record", "queue")
ROUNDS = 30


def _counters(mode):
    return COUNTERS + ("image_commands",) if mode == "compact" else COUNTERS


def _fields(line, prefix):
    tag, _, payload = line.partition(" ")
    if tag != prefix:
        raise ValueError(f"expected {prefix}")
    fields = {}
    for token in payload.split():
        key, sep, value = token.partition("=")
        if not sep or key in fields:
            raise ValueError(f"{tag}: malformed or duplicate field {key}")
        fields[key] = value
    return fields


def _header(line, backend, system, mode):
    if (backend, system) not in SURFACES or mode not in MODES:
        raise ValueError("unsupported backend, system or mode")
    text, _, adapter = line.partition(" adapter=")
    header = _fields(text, "charts.transfer")
    history = mode.startswith("history")
    points = "1143360" if history or mode in ("full", "compact") else "1000000"
    fixed = dict(mode=mode, backend=backend, system=system, warmup="5", rounds=str(ROUNDS),
                 points=points, visible="250000" if history else points,
                 clock="cpu_wall", endpoint="after_frame", gpu_time="0", physical_input="0")
    if header.keys() != fixed.keys() | {"scale", "plot", "software"} or not fixed.items() <= header.items():
        raise ValueError("unexpected workload or timing scope")
    if not adapter.strip() or "=" in adapter or header["software"] not in ("0", "1"):
        raise ValueError("invalid adapter identity")
    scale = header["scale"]
    if not re.fullmatch(r"[0-9]+(?:\.[0-9]+)?", scale) or not isfinite(float(scale)) or float(scale) <= 0:
        raise ValueError("invalid DPI scale")
    if not re.fullmatch(r"[1-9][0-9]{0,3}x[1-9][0-9]{0,3}", header["plot"]):
        raise ValueError("invalid plot size")
    width, height = map(int, header["plot"].split("x"))
    if max(width, height) > 8192 or width * height > 8 * 1024 * 1024:
        raise ValueError("plot exceeds the chart image budget")
    return dict(header, adapter=adapter), 0 if mode in ("idle", "history") else width * height * 4


def _unsigned(value):
    if not re.fullmatch(r"[0-9]{1,20}", value) or int(value) >= 2**64:
        raise ValueError("invalid unsigned sample")
    return int(value)


def percentiles(frames):
    result = {}
    for field in frames[0]:
        if field.endswith("_ns"):
            ordered = sorted(row[field] for row in frames)
            for rank in (50, 95, 99):
                result[f"{field[:-3]}_p{rank}_ns"] = ordered[(ROUNDS * rank - 1) // 100]
    return result


def parse(stdout, backend, system, mode):
    lines = stdout.splitlines()
    if len(lines) != ROUNDS + 2:
        raise ValueError("not a complete lab_charts_transfer run")
    header, image_bytes = _header(lines[0], backend, system, mode)
    phases = PHASES if backend == "metal" else PHASES + ("pacing", "prep", "present")
    required = {"i", *_counters(mode)} | {f"{name}_ns" for name in phases}
    frames = []
    for i, line in enumerate(lines[1:-1]):
        row = {k: _unsigned(v) for k, v in _fields(line, "charts.frame").items()}
        if row.keys() != required or row["i"] != i:
            raise ValueError(f"frame {i}: missing or unexpected fields or index")
        if row["images"] != row["requested"]:
            raise ValueError(f"frame {i}: requested and submitted image bytes differ")
        if mode == "compact":
            if not 0 < row["images"] <= image_bytes * 3 // 4 or row["images"] % 512:
                raise ValueError(f"frame {i}: invalid compact atlas payload")
            if not 1 <= row["image_commands"] <= min(24, row["commands"]):
                raise ValueError(f"frame {i}: invalid image commands")
        elif row["images"] != image_bytes:
            raise ValueError(f"frame {i}: unexpected image traffic")
        if not min(row["commands"], row["batches"], row["draws"]) or row["update_ns"] > row["elapsed_ns"]:
            raise ValueError(f"frame {i}: invalid draw counts or update time")
        frames.append(row)
    summary = {name: sum(row[name] for row in frames) for name in ("images", "glyphs")}
    printed = ("elapsed", "build", "submit", "renderer") + (() if backend == "metal" else ("present",))
    summary.update({k: v for k, v in percentiles(frames).items() if k.partition("_")[0] in printed})
    expected = {k: str(v) for k, v in summary.items()}
    if _fields(lines[-1], "charts.summary") != dict(expected, checks="ok"):
        raise ValueError("summary does not match raw frames")
    return dict(header=header, frames=frames, summary=summary)


def require_pairs(pairs):
    if not pairs or len(pairs) % 2 or any(len(pair) != 2 for pair in pairs):
        raise ValueError("need a positive even number of complete pairs")


def require_same_work(reference, run):
    if run["header"] != reference["header"]:
        raise ValueError("workload, adapter, scale or surface changed between processes")
    counters = _counters(reference["header"]["mode"])
    for before, frame in zip(reference["frames"], run["frames"], strict=True):
        for key in counters:
            if before[key] != frame[key]:
                raise ValueError(f"frame {frame['i']}: {key} changed between processes "
                                 f"({before[key]} vs {frame[key]}, mode={run['header']['mode']})")


def paired_timings(pairs):
    """Compare validated runs, not a pool of frames from different processes."""
    samples = [[percentiles(run["frames"]) for run in pair] for pair in pairs]
    return {name: metric([(a[name], b[name]) for a, b in samples]) for name in samples[0][0]}


def compare(pairs):
    require_pairs(pairs)
    for pair in pairs:
        for run in pair:
            require_same_work(pairs[0][0], run)
    return paired_timings(pairs)
