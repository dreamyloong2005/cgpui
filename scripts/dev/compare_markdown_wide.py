#!/usr/bin/env python3
"""Compare two trusted wide_line_test executables, rotating four workloads."""
import subprocess

if __package__:
    from .compare_chart_cost import pin
    from .markdown_pairs import report_cli, rotate
    from .markdown_wide_samples import GROUPS, SCHEMA, compare, parse
else:
    from compare_chart_cost import pin
    from markdown_pairs import report_cli, rotate
    from markdown_wide_samples import GROUPS, SCHEMA, compare, parse


def launch(path, flags):
    run = subprocess.run([str(path), *flags], capture_output=True, timeout=60)
    run.check_returncode()
    stdout = run.stdout.decode("ascii")
    return dict(parse(stdout, flags), exit_code=run.returncode, stdout=stdout, stderr=run.stderr.decode("utf-8"))


def collect(baseline, candidate, count=30):
    report = rotate(baseline, candidate, count, GROUPS, launch)
    return dict(report, schema=SCHEMA, summary=compare(report["pairs"], count, schema=SCHEMA))


def main(argv=None):
    report_cli(argv, __doc__, __file__, collect, pin)


if __name__ == "__main__":
    main()
