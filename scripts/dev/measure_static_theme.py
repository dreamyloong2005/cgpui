"""Windows desktop R0: compare two static-tree workloads with one observer setting."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

if __package__:
    from . import benchmark_evidence as files
    from . import static_theme_samples as samples, vulkan_damage_host as host
    from .chart_pairs import identity
else:
    import benchmark_evidence as files
    import static_theme_samples as samples
    import vulkan_damage_host as host
    from chart_pairs import identity


def save(path, data):
    with path.open('x', encoding='utf-8') as stream:
        json.dump(data, stream, indent=2, allow_nan=False)


def release_commands(commands, *, reserve=False):
    units = ('native.cpp', 'scene.cpp', 'trace.cpp') + (('reservation.cpp',) if reserve else ())
    return files.release_commands(commands, 'tests/performance/static_theme', units)


def child_environment(backend):
    env = dict(os.environ, CGPUI_RENDERER=backend)
    env.pop('CGPUI_VULKAN_PARTIAL_REDRAW', None)
    return env


def run_process(probe, output, index, inputs, mode, env, check, previous):
    """The evidence label can include a build role; the native argument never does."""
    backend, path, label = inputs['backend'], inputs['path'], inputs['order'][index]
    reserve = inputs.get('reserve_bytes', 0) if label.startswith('candidate-') else 0
    args = [str(probe), backend, mode, path] + (['reserve'] if reserve else [])
    check(host.sample())
    stem = f'{index:02}-{label}'
    raw = output / (stem + '.log')
    record_file = output / (stem + '.json')
    print(stem, flush=True)
    with raw.open('xb') as stream:
        try:
            child = subprocess.run(args, env=env, stdout=stream,
                                   stderr=subprocess.STDOUT, timeout=240)
        except subprocess.TimeoutExpired:
            stream.flush()
            save(record_file, dict(timeout_seconds=240, raw=identity(raw)))
            raise
    after = host.sample()
    data = raw.read_bytes()
    receipt = dict(mode=label, exit=child.returncode, raw=files.byte_identity(raw, data), host=after)
    save(record_file, receipt)
    if child.returncode:
        raise ValueError(f'Static theme process failed: {stem}, exit {child.returncode}')
    check(after)
    run = samples.parse(data.decode('utf-8', errors='surrogateescape'), mode, reserve_bytes=reserve)
    if run['backend'] != backend or run['observed'] != int(path == 'observed'):
        raise ValueError('Unexpected backend or observer setting')
    if previous and any(run[k] != previous[k] for k in ('software', 'vendor', 'adapter', 'luid', 'scale_milli')):
        raise ValueError('Static theme adapter or scale changed')
    return receipt, run


def record(probe, commands, output, backend, pairs=6, *, observed=False):
    if backend not in ('vulkan', 'dx12') or not 6 <= pairs <= 30 or pairs % 2:
        raise ValueError('Expected Windows Vulkan or DX12 and an even 6..30 pairs')
    probe, commands = probe.resolve(strict=True), commands.resolve(strict=True)
    desktop = host.sample()
    host.admit(desktop)
    order = list(samples.ORDER) * (pairs // 2)
    path = 'observed' if observed else 'plain'
    env = child_environment(backend)
    inputs = dict(backend=backend, path=path, order=order, host=desktop, environment=host.environment(),
                  binary=identity(probe), database=identity(commands), selected=release_commands(commands))
    output.mkdir(parents=True, exist_ok=False)
    save(output / 'inputs.json', inputs)

    def check(sample):
        if (sample != desktop or inputs['binary'] != identity(probe) or
                inputs['database'] != identity(commands)):
            raise ValueError('Static theme desktop or build changed')

    evidence, runs = [], []
    for i, mode in enumerate(order):
        receipt, run = run_process(probe, output, i, inputs, mode, env, check, runs[0] if runs else None)
        runs.append(run)
        evidence.append(receipt)
    summary = samples.summarize(runs)
    check(host.sample())
    files.check_saved(output, inputs, evidence)
    save(output / 'report.json', dict(inputs=inputs, evidence=evidence, summary=summary))
    return summary


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ('probe', 'commands', 'output'):
        cli.add_argument(name, type=Path)
    cli.add_argument('backend', choices=['vulkan', 'dx12'])
    cli.add_argument('--pairs', type=int, default=6)
    cli.add_argument('--observed', action='store_true')
    try:
        result = record(**vars(cli.parse_args()))
        print(f"Recorded {result['paired']['pairs']} pairs; software={result['identity']['software']}")
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        print(f'Static theme: {error}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
