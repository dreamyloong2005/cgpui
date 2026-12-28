"""Windows: compare two trusted Release lab_progress_probe builds with observation disabled."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

if __package__:
    from . import progress_version_evidence as evidence
    from .verify_benchmark_lease import exclusive
else:
    import progress_version_evidence as evidence
    from verify_benchmark_lease import exclusive


def save(path, data):
    with path.open('x', encoding='utf-8') as f:
        json.dump(data, f, indent=2, allow_nan=False)


def measure(baseline, baseline_commands, candidate, candidate_commands, output, backend,
            *, pairs=6, verify=False):
    builds = {role: (exe.resolve(strict=True), db.resolve(strict=True))
              for role, exe, db in (('baseline', baseline, baseline_commands),
                                    ('candidate', candidate, candidate_commands))}
    if verify:
        return evidence.verify(builds, output, backend, pairs)
    files, host, samples = evidence.files, evidence.host, evidence.samples
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith('CGPUI_')}
    env['CGPUI_RENDERER'] = backend

    def check():
        files.same(inputs['host'], host.sample(), 'desktop')
        files.same(inputs['environment'], host.environment(), 'environment')
        evidence.check_builds(builds, inputs)

    # This original probe predates desktop leases. Do not queue or interleave
    # another visible test between the two members of any pair.
    with exclusive():
        inputs = evidence.inputs_for(builds, backend, pairs, host.sample(), host.environment())
        output.mkdir(parents=True, exist_ok=False)
        save(output / 'inputs.json', inputs)
        receipts, runs = [], []
        for i, role in enumerate(inputs['order']):
            exe = builds[role][0]
            stem = f'{i:02}-{role}'
            raw, err = output / (stem + '.log'), output / (stem + '.err')
            check()
            print(stem, flush=True)
            with raw.open('xb') as stdout, err.open('xb') as stderr:
                args = [str(exe), str(inputs['warmup']), str(inputs['samples'])]
                child = subprocess.run(args, cwd=exe.parent, env=env, stdout=stdout,
                                       stderr=stderr, stdin=subprocess.DEVNULL, timeout=240)
            check()
            data = raw.read_bytes()
            receipt = dict(mode=role, exit=child.returncode, raw=files.byte_identity(raw, data), host=inputs['host'])
            save(output / (stem + '.json'), receipt)
            if child.returncode or err.read_bytes():
                raise ValueError(f'Progress process failed or emitted diagnostics: {stem}')
            run = samples.parse(data, backend)
            if runs:
                files.same(runs[0]['identity'], run['identity'], 'Progress device or workload')
            receipts.append(receipt)
            runs.append(run)
        summary = samples.summarize(runs)
        files.check_saved(output, inputs, receipts)
        evidence.check_diagnostics(output, inputs['order'])
        check()
        save(output / 'report.json', dict(inputs=inputs, evidence=receipts, summary=summary))
    return summary


def main():
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for name in ('baseline', 'baseline_commands', 'candidate', 'candidate_commands', 'output'):
        cli.add_argument(name, type=Path)
    cli.add_argument('backend', choices=['dx12', 'vulkan'])
    cli.add_argument('--pairs', type=int, default=6, help='Even 6..30 pairs per backend')
    cli.add_argument('--verify', action='store_true', help='Offline replay without acquiring the desktop')
    try:
        args = cli.parse_args()
        summary = measure(**vars(args))
        print(f"{'Verified' if args.verify else 'Recorded'} {summary['pairs']} Progress pairs")
    except (OSError, ValueError, TypeError, KeyError, subprocess.TimeoutExpired) as exc:
        print(f'Progress versions: {exc}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
