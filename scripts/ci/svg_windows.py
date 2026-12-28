"""Native Windows x64 SVG archive trial. Opens test windows; never updates the default build."""
import argparse
import ctypes
import json
import os
from pathlib import Path
from struct import error as StructError
import subprocess
import sys

from size_tools import studio_maps, svg_native, svg_stage, windows
from windows_session import session


def environment():
    return windows.devices() | session()


def save(path, data):
    with path.open('x', encoding='utf8') as stream:
        json.dump(data, stream, indent=2, allow_nan=False)


def run(root, backends, short, studio, linker):
    inputs = svg_native.fixtures() if studio else None
    root.mkdir()
    metadata = svg_stage.stage(root, studio, linker)
    save(root / 'build.json', metadata)
    svg_native.check_programs(root, metadata)
    start = environment()
    save(root / 'environment.json', start)

    def check_session():
        if any(start[k] != v for k, v in session().items()):
            raise ValueError('Power or session changed during the trial')

    cases = {}
    for backend in backends:
        case = svg_native.measure(root, backend, short, check_session)
        if inputs:
            case['studio'] = svg_native.studio_runs(root, backend, inputs, case['device'])
        save(root / backend / 'result.json', case)
        if environment() != start:
            raise ValueError('Host device, power, refresh rate or session changed during the trial')
        cases[backend] = case
    svg_native.check_programs(root, metadata)
    limits = ['No cache flush, distribution, device recovery or physical input/display acceptance.',
              'Intervals and backend CPU scopes are not GPU durations. Capture runs are separate.',
              'AC power and session sampled around each probe, not continuously. '
              'No allocation or residency measurements.']
    if short:
        limits.append('Short diagnostic sample, not the P0 repetition count.')
    if start['session'] != 'unlocked' or start['remote']:
        limits.append('No verified unlocked local desktop. Timings are diagnostic only.')
    if (not start.get('video_controllers') or not start.get('power_scheme') or
            start.get('ac_line') not in (0, 1)):
        limits.append('Incomplete device or power metadata.')
    if any(case['device']['software'] for case in cases.values()):
        limits.append('Software renderer detected. Do not treat as hardware results.')
    save(root / 'report.json', dict(schema='cgpui.svg-windows/v2', status='experiment_only',
                                    build=metadata, host=start, cases=cases, limitations=limits))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='New evidence directory, existing parent')
    parser.add_argument('--backend', choices=['dx12', 'vulkan', 'both'], default='both')
    parser.add_argument('--short', action='store_true', help='2 launch pairs; 2 steady pairs, 12 warmup + 60 frames')
    parser.add_argument('--studio', action='store_true', help='Also run 11 example smokes and the Studio probe; '
                        'requires trusted PDFium, PDF and media fixtures and opt-in audio')
    args = parser.parse_args(argv)
    if os.name != 'nt' or ctypes.sizeof(ctypes.c_void_p) != 8:
        parser.error('Run from a Windows x64 MSVC developer shell with 64-bit Python')
    root = args.directory.absolute()
    try:
        linker = studio_maps.preflight(root)
        backends = ('dx12', 'vulkan') if args.backend == 'both' else (args.backend,)
        run(root, backends, args.short, args.studio, linker)
    except (OSError, ValueError, KeyError, TypeError, StructError, subprocess.SubprocessError) as exc:
        print(f'SVG window trial failed: {exc}', file=sys.stderr)
        return 2
    print(root / 'report.json')
    return 0


if __name__ == '__main__':
    sys.exit(main())
