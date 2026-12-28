"""Verify exact pixels first, then measure the same workload without readback in balanced AB/BA pairs."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

if __package__:
    from . import benchmark_evidence as files
    from . import vulkan_damage_plain as plain
    from . import vulkan_damage_host as host
    from .chart_pairs import identity
    from .vulkan_damage_samples import parse
    from .vulkan_damage_summary import ABBA, summarize
else:
    import benchmark_evidence as files
    import vulkan_damage_plain as plain
    import vulkan_damage_host as host
    from chart_pairs import identity
    from vulkan_damage_samples import parse
    from vulkan_damage_summary import ABBA, summarize


def save(path, data):
    with path.open('x', encoding='utf-8') as file:
        json.dump(data, file, indent=2, allow_nan=False)


def read_run(path, mode, untraced, *, mixed=False):
    return parse_run(path.read_bytes(), mode, untraced, mixed=mixed)


def parse_run(data, mode, untraced, *, mixed=False):
    # Windows driver diagnostics on stderr can use a local code page.
    # Keep undecodable bytes invalid inside the ASCII damage protocol.
    parser = plain.parse if untraced and mode != 'verify' else parse
    return parser(data.decode('utf-8', errors='surrogateescape'), mode, mixed=mixed)


def build_record(commands, *, untraced=False, mixed=False):
    data = commands.read_bytes()
    rows = files.parse(data)
    database = files.byte_identity(commands, data)
    if mixed:
        # Keep the original geometry-only database selection reproducible.
        names = ['probe', 'workload_test_support', 'verify_test_support', 'overlay_test_support',
                 'sequence_test_support', 'changes_test_support']
        names.append('plain_test_support' if untraced else 'measure_test_support')
        if not untraced:
            names.extend(['profile_commands_test_support', 'output_test_support'])
        selected = files.release_rows(rows, 'tests/renderer', ['vulkan_damage_' + n + '.cpp' for n in names])
        selected.update(files.release_rows(rows, 'src/renderer/vulkan', (
            'vulkan_damage_history.cpp', 'vulkan_presentation.cpp', 'vulkan_frame_diagnostic_resources.cpp')))
        return dict(database=database, selected=selected)
    if not isinstance(rows, list) or not all(isinstance(row, dict) for row in rows):
        raise ValueError('Expected a compile_commands array')
    required = ('vulkan_damage_probe.cpp', 'vulkan_damage_workload_test_support.cpp',
                'vulkan_damage_history.cpp', 'vulkan_presentation.cpp')
    if untraced:
        required += ('vulkan_damage_plain_test_support.cpp', 'vulkan_damage_verify_test_support.cpp',
                     'vulkan_frame_diagnostic_resources.cpp')
    selected = {}
    for name in required:
        matches = [row for row in rows if str(row.get('file', '')).replace('\\', '/').split('/')[-1] == name]
        if len(matches) != 1 or not (matches[0].get('arguments') or matches[0].get('command')):
            raise ValueError(f'Need one build command for {name}')
        selected[name] = matches[0]
    return dict(database=database, selected=selected)


def record(probe, commands, output, pairs, *, untraced=False, mixed=False):
    if not 6 <= pairs <= 30 or pairs % 2:
        raise ValueError('Need an even number of 6..30 pairs')
    executable = probe.resolve(strict=True)
    commands = commands.resolve(strict=True)
    initial = host.sample()
    host.admit(initial)
    sequence = plain.ORDER if untraced else ABBA
    order = ['verify', *(sequence * (pairs // 2))]
    metadata = dict(binary=identity(executable), host=initial, environment=host.environment(),
                    build=build_record(commands, untraced=untraced, mixed=mixed), order=order,
                    timing='plain' if untraced else 'profiled')
    if mixed:
        metadata['mixed'] = 1
    output.mkdir(parents=True, exist_ok=False)
    save(output / 'inputs.json', metadata)
    env = dict(os.environ, CGPUI_RENDERER='vulkan')
    env.pop('CGPUI_VULKAN_PARTIAL_REDRAW', None)

    def check(sample):
        if (sample != initial or identity(executable) != metadata['binary']
                or identity(commands) != metadata['build']['database']):
            raise ValueError('Desktop, power, binary or build record changed')

    evidence = []
    runs = []
    for index, mode in enumerate(order):
        check(host.sample())
        stem = f'{index:02}-{mode}'
        print(stem, flush=True)
        raw = output / (stem + '.log')
        with raw.open('xb') as stream:
            try:
                args = [str(executable), mode] + (['mixed'] if mixed else [])
                process = subprocess.run(args, stdout=stream,
                                         stderr=subprocess.STDOUT, env=env, timeout=240)
            except subprocess.TimeoutExpired:
                stream.flush()
                save(output / (stem + '.json'), dict(timeout_seconds=240, raw=identity(raw)))
                raise
        after = host.sample()
        data = raw.read_bytes()
        receipt = dict(mode=mode, exit=process.returncode, host=after, raw=files.byte_identity(raw, data))
        save(output / (stem + '.json'), receipt)
        if process.returncode:
            raise ValueError(f'Failed {stem}: exit {process.returncode}; see {raw}')
        check(after)
        run = parse_run(data, mode, untraced, mixed=mixed)
        if index and any(run[k] != runs[0][k] for k in ('vendor', 'luid')):
            raise ValueError('Adapter changed after pixel verification')
        evidence.append(receipt)
        runs.append(run)
    summary = plain.summarize(runs[0], runs[1:]) if untraced else summarize(runs[0], runs[1:])
    files.check_saved(output, metadata, evidence)
    save(output / 'report.json', dict(inputs=metadata, evidence=evidence, summary=summary))
    return summary


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    cli.add_argument('probe', type=Path)
    cli.add_argument('commands', type=Path, help='compile_commands.json from this build')
    cli.add_argument('output', type=Path, help='new output directory')
    cli.add_argument('--pairs', type=int, default=6)
    cli.add_argument('--mixed', action='store_true', help='Interrupt geometry with text, image and both layers')
    cli.add_argument('--untraced', action='store_true',
                     help='After pixel verification, time returns without Vulkan hooks, queries or memory sampling')
    args = cli.parse_args(argv)
    try:
        summary = record(args.probe, args.commands, args.output, args.pairs, untraced=args.untraced, mixed=args.mixed)
        print(f"Verified {summary['paired']['pairs']} pairs; see {args.output / 'report.json'}")
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        print(f'Vulkan damage: {error}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
