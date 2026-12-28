#!/usr/bin/env python3
"""Interleave full and compact uploads in one trusted lab_charts_transfer binary."""
import argparse
import json
from pathlib import Path
import platform
import subprocess

if __package__:
    from .chart_pairs import interleave_modes, metric
    from .chart_transfer_samples import SURFACES, paired_timings, require_pairs, require_same_work
    from .compare_chart_transfer import with_session
else:
    from chart_pairs import interleave_modes, metric
    from chart_transfer_samples import SURFACES, paired_timings, require_pairs, require_same_work
    from compare_chart_transfer import with_session

MODES = ("full", "compact")


def compare(pairs):
    """Permit packing differences between modes, never drift within a mode."""
    require_pairs(pairs)
    for full, compact in pairs:
        require_same_work(pairs[0][0], full)
        require_same_work(pairs[0][1], compact)
        if full["header"]["mode"] != "full" or compact["header"] != dict(full["header"], mode="compact"):
            raise ValueError("expected full and compact on the same surface and adapter")
        for a, b in zip(full["frames"], compact["frames"], strict=True):
            extra = b["image_commands"] - 1
            if (b["images"] >= a["images"] or b["glyphs"] != a["glyphs"] or
                    b["commands"] != a["commands"] + extra or b["draws"] != a["draws"] + extra):
                raise ValueError(f"frame {a['i']}: unexpected transfer or draw differences")
    result = paired_timings(pairs)
    result["images"] = metric([(a["summary"]["images"], b["summary"]["images"]) for a, b in pairs])
    return result


def collect(binary, count, backend, system):
    return with_session(backend, system, lambda run: interleave_modes(binary, MODES, count, run, compare))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("backend", choices=sorted({backend for backend, _ in SURFACES}))
    parser.add_argument("system", choices=sorted({system for _, system in SURFACES}))
    parser.add_argument("--pairs", type=int, default=12)
    parser.add_argument("--output", required=True, type=Path, help="new JSON file in an existing directory")
    args = parser.parse_args()
    try:
        if args.output.exists() or not args.output.parent.is_dir():
            raise ValueError("expected a new file in an existing directory")
        report = collect(args.binary, args.pairs, args.backend, args.system)
        report.update(schema="cgpui.chart-packing.v1", system=platform.system(), machine=platform.machine(),
                      gpu_time_measured=False, physical_input=False)
        data = json.dumps(report, indent=2, allow_nan=False)
        with args.output.open("x", encoding="utf-8") as stream:
            stream.write(data + "\n")
    except (OSError, subprocess.SubprocessError, ValueError) as error:
        parser.error(str(error))
    header = report["pairs"][0][0]["header"]
    print(f"full/compact {args.backend}/{args.system} {header['adapter']} software={header['software']} "
          f"plot={header['plot']} CPU wall to after_frame; images=bytes per process over 30 frames")
    for name, row in report["summary"].items():
        if name != "images" and "_p50_" not in name:
            continue
        change = row["median_change"]
        ratio = "n/a" if change is None else f"{change:+.2f}%"
        print(f"{name}={row['medians']} paired={ratio} wins={row['wins']}/{args.pairs}")


if __name__ == "__main__":
    main()
