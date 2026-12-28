"""Shared process rotation, binary verification and reporting for Markdown CPU probes."""
import argparse
import json
import os
from pathlib import Path
import platform
import subprocess

if __package__:
    from .chart_pairs import identity
else:
    from chart_pairs import identity


def rotate(baseline, candidate, count, groups, launch):
    if type(count) is not int or count <= 0 or count % 2:
        raise ValueError("--pairs must be positive and even")
    paths = [path.resolve(strict=True) for path in (baseline, candidate)]
    inputs = [identity(path) for path in paths]
    if inputs[0]["sha256"] == inputs[1]["sha256"]:
        raise ValueError("expected distinct binaries")
    names = list(groups)
    warmup = {g: [launch(path, flags) for path in paths] for g, flags in groups.items()}
    pairs = {g: [] for g in names}
    schedule = []
    for i in range(count):
        start = i % len(names)
        order = names[start:] + names[:start]
        schedule.append(dict(round=i + 1, groups=order, launch="BA" if i % 2 else "AB"))
        for group in order:
            pair = [None, None]
            for side in (i % 2, 1 - i % 2):
                pair[side] = launch(paths[side], groups[group])
            pairs[group].append(pair)
    if inputs != [identity(path) for path in paths]:
        raise ValueError("input changed during collection")
    return dict(inputs=inputs, flags=groups, rounds=count, pair_order=["baseline", "candidate"],
                warmup_excluded=warmup, schedule=schedule, pairs=pairs)


def report_cli(argv, description, script, collect, pin):
    parser = argparse.ArgumentParser(description=description, allow_abbrev=False)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--pairs", type=int, default=30, help="positive even number of pairs per group")
    parser.add_argument("--cpu", type=int, help="logical CPU in this process's allowed set")
    parser.add_argument("--output", required=True, type=Path, help="new JSON file in an existing directory")
    args = parser.parse_args(argv)
    try:
        if os.path.lexists(args.output) or not args.output.parent.is_dir():
            raise ValueError("output must be a new path in an existing directory")
        if args.cpu is not None:
            pin(args.cpu)
        report = collect(args.baseline, args.candidate, args.pairs)
        report.update(cpu=args.cpu, system=platform.system(),
                      machine=platform.machine(), kernel=platform.release(), script=identity(Path(script)),
                      gpu=False, physical_input=False, units="us", p95_method="nearest-rank")
        text = json.dumps(report, indent=2, allow_nan=False)
        with args.output.open("x", encoding="utf-8") as stream:
            stream.write(text + "\n")
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.error(str(error))
    for group, metrics in report["summary"].items():
        for name, row in metrics.items():
            print(group, name, "medians", row["medians"], "p95", row["p95"], "wins", row["wins"])
