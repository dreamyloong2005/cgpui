#!/usr/bin/env python3
"""Pair two trusted lab_markdown_table_cost or lab_markdown_cursor_cost executables."""
import argparse
import json
from pathlib import Path
import platform
import subprocess

if __package__:
    from .chart_pairs import interleave
    from .compare_chart_cost import pin
    from .markdown_cost_samples import compare, parse
else:
    from chart_pairs import interleave
    from compare_chart_cost import pin
    from markdown_cost_samples import compare, parse

FLAGS = {"table": [], "rows": ["--rows"], "columns": ["--columns"],
         "cursor": [], "edits": ["--edits"], "transactions": ["--transactions"], "actions": ["--actions"]}


def collect(baseline, candidate, mode, count):
    def run(binary):
        output = subprocess.check_output([str(binary), *FLAGS[mode]], encoding="utf-8", timeout=60)
        return parse(output, mode)

    return interleave(baseline, candidate, count, run, lambda pairs: compare(pairs, mode))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("mode", choices=FLAGS)
    parser.add_argument("--pairs", type=int, default=8)
    parser.add_argument("--cpu", type=int, help="optional logical CPU in this process's allowed set")
    parser.add_argument("--output", required=True, type=Path, help="new JSON file in an existing directory")
    args = parser.parse_args()
    try:
        if args.output.exists():
            raise FileExistsError(args.output)
        if args.cpu is not None:
            pin(args.cpu)
        report = collect(args.baseline, args.candidate, args.mode, args.pairs)
        report.update(schema="cgpui.markdown-cost.v1", mode=args.mode, cpu=args.cpu,
                      system=platform.system(), machine=platform.machine(), gpu=False, physical_input=False)
        data = json.dumps(report, indent=2, allow_nan=False)
        with args.output.open("x", encoding="utf-8") as stream:
            stream.write(data + "\n")
    except (OSError, subprocess.SubprocessError, ValueError) as error:
        parser.error(str(error))
    for group, metrics in report["summary"].items():
        for name, row in metrics.items():
            change = row["median_change"]
            ratio = "n/a" if change is None else f"{change:+.2f}%"
            print(f"{group}: {name}={row['medians']} paired={ratio} wins={row['wins']}/{args.pairs}")


if __name__ == "__main__":
    main()
