"""Recompute the two R0 static-theme campaigns offline, keeping observer settings separate."""
import argparse
import json
from pathlib import Path
import sys

if __package__:
    from . import benchmark_evidence as files, measure_static_theme as driver
    from . import static_theme_admission
else:
    import benchmark_evidence as files
    import measure_static_theme as driver
    import static_theme_admission


def _replay(root, build, observed, admission):
    inputs = files.read(root / 'inputs.json')
    order = inputs['order']
    if not isinstance(order, list) or not 12 <= len(order) <= 60 or len(order) % 4:
        raise ValueError('Incomplete static theme campaign')
    expected = list(driver.samples.ORDER) * (len(order) // 4)
    backend = inputs['backend']
    if backend not in ('dx12', 'vulkan') or not isinstance(inputs['environment'], dict):
        raise ValueError('Invalid Windows static theme configuration')
    desktop = inputs['host']
    driver.host.admit(desktop)
    files.same(dict(**build, backend=backend, order=expected, host=desktop,
                    path='observed' if observed else 'plain', environment=inputs['environment']),
               inputs, 'campaign inputs')
    runs, receipts = [], []
    for i, mode in enumerate(expected):
        receipt, data = files.completed_log(root, i, mode, desktop)
        run = driver.samples.parse(data.decode('utf-8', errors='surrogateescape'), mode)
        if run['backend'] != backend or run['observed'] != int(observed):
            raise ValueError('Unexpected backend or observer setting')
        receipts.append(receipt)
        runs.append(run)
    summary = driver.samples.summarize(runs)
    files.same(dict(inputs=inputs, evidence=receipts, summary=summary),
               files.read(root / 'report.json'), 'report')
    return inputs, summary, static_theme_admission.describe(runs) if admission else None


def compare(probe, commands, plain, observed, *, admission=False):
    probe, commands = probe.resolve(strict=True), commands.resolve(strict=True)
    build = dict(binary=driver.identity(probe), database=driver.identity(commands),
                 selected=driver.release_commands(commands))
    left, control, baseline = _replay(plain, build, False, admission)
    right, traced, instrumented = _replay(observed, build, True, admission)
    for key in ('host', 'environment', 'order'):
        files.same(left[key], right[key], key)
    identity = {k: v for k, v in control['identity'].items() if k != 'observed'}
    files.same(dict(identity, observed=1), traced['identity'], 'adapter, scale or workload')
    # Pairs are alternate minus stable *within* their respective campaigns.
    # Observer on/off are not interleaved; do not subtract their frame times.
    result = dict(binary=build['binary'], database=build['database'], host=left['host'],
                  environment=left['environment'], identity=identity, pairs=control['paired']['pairs'],
                  plain=control['paired']['metrics'], observed=traced['paired']['metrics'])
    if admission:
        result['admission'] = dict(plain=baseline, observed=instrumented)
    return result


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--admission', action='store_true',
                     help='Describe one, two and more tries per callback, not causal costs')
    for name in ('probe', 'commands', 'plain', 'observed'):
        cli.add_argument(name, type=Path)
    try:
        print(json.dumps(compare(**vars(cli.parse_args())), allow_nan=False, indent=2))
    except (OSError, ValueError, KeyError, TypeError) as exc:
        print(f'Invalid static theme comparison: {exc}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
