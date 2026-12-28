"""Windows R0: pair distinct builds or compare one build with and without command reservation."""
import argparse
from pathlib import Path
import subprocess
import sys

if __package__:
    from . import benchmark_evidence as files, measure_static_theme as driver
    from . import static_theme_version_evidence as evidence, static_theme_version_samples as versions
else:
    import benchmark_evidence as files
    import measure_static_theme as driver
    import static_theme_version_evidence as evidence
    import static_theme_version_samples as versions


def measure(baseline, baseline_commands, candidate, candidate_commands, output, backend,
            *, observed=False, pairs=6, verify=False, reserve=False):
    builds = {role: (exe.resolve(strict=True), db.resolve(strict=True))
              for role, exe, db in (('baseline', baseline, baseline_commands),
                                    ('candidate', candidate, candidate_commands))}
    if verify:
        return evidence.verify(builds, output, backend, observed, pairs, reserve=reserve)
    host = driver.host
    inputs = evidence.inputs_for(builds, backend, observed, pairs, host.sample(), host.environment(), reserve=reserve)
    env = driver.child_environment(backend)
    output.mkdir(parents=True, exist_ok=False)
    driver.save(output / 'inputs.json', inputs)

    def check(desktop):
        files.same(inputs['host'], desktop, 'desktop')
        files.same(inputs['environment'], host.environment(), 'environment')
        evidence.check_builds(builds, inputs)

    receipts, runs = [], []
    for i, (role, mode) in enumerate(versions.launches(pairs)):
        receipt, run = driver.run_process(builds[role][0], output, i, inputs, mode, env, check,
                                          runs[0] if runs else None)
        versions.validate_run(run)
        receipts.append(receipt)
        runs.append(run)
    summary = versions.summarize(runs)
    files.check_saved(output, inputs, receipts)
    check(host.sample())
    driver.save(output / 'report.json', dict(inputs=inputs, evidence=receipts, summary=summary))
    return summary


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ('baseline', 'baseline_commands', 'candidate', 'candidate_commands', 'output'):
        cli.add_argument(name, type=Path)
    cli.add_argument('backend', choices=['dx12', 'vulkan'])
    cli.add_argument('--pairs', type=int, default=6, help='Pairs per workload (even, 6..30)')
    cli.add_argument('--observed', action='store_true')
    cli.add_argument('--reserve', action='store_true', help='Same EXE and database on both sides; B reserves commands')
    cli.add_argument('--verify', action='store_true', help='Recompute without starting either executable')
    try:
        args = cli.parse_args()
        result = measure(**vars(args))
        action = 'Verified' if args.verify else 'Recorded'
        print(f"{action} {result['pairs_per_mode']} pairs per workload, candidate minus baseline")
    except (OSError, ValueError, TypeError, KeyError, subprocess.TimeoutExpired) as exc:
        print(f'Static theme versions: {exc}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
