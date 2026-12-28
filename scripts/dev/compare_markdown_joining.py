#!/usr/bin/env python3
"""Compare rich_joining_cost_test builds in both script orders on a native text backend."""
import subprocess

if __package__:
    from .compare_chart_cost import pin
    from .markdown_pairs import report_cli, rotate
    from .markdown_joining_samples import GROUPS, compare, parse
else:
    from compare_chart_cost import pin
    from markdown_pairs import report_cli, rotate
    from markdown_joining_samples import GROUPS, compare, parse


def launch(path, flags):
    run = subprocess.run([str(path), *flags], capture_output=True, timeout=60, check=True)
    stdout = run.stdout.decode("ascii")
    parse(stdout, flags)
    return dict(exit_code=run.returncode, stdout=stdout, stderr=run.stderr.decode("utf-8"))


def collect(baseline, candidate, count=30):
    report = rotate(baseline, candidate, count, GROUPS, launch)
    # Validate the excluded runs against the first measured workload too.
    compare({g: [report["warmup_excluded"][g], report["pairs"][g][0]] for g in GROUPS}, 2)
    return dict(report, schema="cgpui.rich-joining.v1", summary=compare(report["pairs"], count))


def main(argv=None):
    report_cli(argv, __doc__, __file__, collect, pin)


if __name__ == "__main__":
    main()
