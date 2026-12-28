"""Compare two isolated GCC/Linux windows with section GC and/or the SVG archive."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import platform
from struct import error as StructError
import subprocess
import sys

from size_tools.build import ROOT
from size_tools.svg_elf_link import VARIANTS, stage
from size_tools.svg_native import execute, fixture_files, studio_runs
from size_tools.svg_targets import PROBES
from size_tools.svg_trace import parse, readback


def check(root, build):
    for name, results in build['programs'].items():
        for variant, row in results.items():
            program = root / variant / name
            if sha256(program.read_bytes()).hexdigest() != row['exe_sha256']:
                raise ValueError(f'Changed staged ELF: {program}')
            if build['profile'] == 'dev-lines':
                symbols = root / 'symbols' / variant / row['debug_file']
                if sha256(symbols.read_bytes()).hexdigest() != row['debug_sha256']:
                    raise ValueError(f'Changed separate symbols: {symbols}')


def exercise(root, system):
    directory = root / system
    directory.mkdir()
    result = dict(warmup=12, samples=60, probes={})
    for workload, name in PROBES.items():
        for variant in VARIANTS:
            key = f'{workload}-{variant}'
            print(system, key, flush=True)
            exe = root / variant / name
            for mode in ('pixels', 'steady'):
                log = directory / f'{key}-{mode}.txt'
                arg = log.with_suffix('.pixels') if mode == 'pixels' else '73'
                execute(exe, log, ['vulkan', mode, arg], {'CGPUI_LINUX_BACKEND': system})
                device, values = parse(log.read_bytes(), workload, 'vulkan', mode, 12, 60)
                if result.setdefault('device', device) != device:
                    raise ValueError('Changed Vulkan device or viewport')
                if mode == 'pixels':
                    capture = readback(arg, device)
                    if result.setdefault('capture', capture) != capture:
                        raise ValueError(f'ELF image mismatch: {system}/{key}')
                else:
                    result['probes'][key] = dict(total_upload_bytes=values['total_upload_bytes'],
                                                 steady_upload_bytes=sum(values['upload_bytes']))
    return result


def save(path, data):
    with path.open('x', encoding='utf8') as stream:
        json.dump(data, stream, indent=2, allow_nan=False)


def run(root, profile, systems, studio=False):
    if (root.name in ('', '.', '..') or root.is_relative_to(ROOT / 'target')
            or any((p / 'build.ninja').exists() for p in root.parents)
            or os.path.lexists(root) or root.parent.resolve(strict=True) != root.parent):
        raise ValueError('Use a new directory outside the build tree')
    if studio and profile != 'release':
        raise ValueError('The Studio controls require --profile release')
    inputs = fixture_files(('CGPUI_PDFIUM', 'CGPUI_PDF_FIXTURE')) if studio else None
    root.mkdir()
    build = stage(root, profile, studio)
    save(root / 'build.json', build)
    check(root, build)
    cases = {}
    for system in systems:
        cases[system] = exercise(root, system)
        if inputs:
            cases[system]['studio'] = studio_runs(root, 'vulkan', inputs, cases[system]['device'], system, VARIANTS)
        save(root / system / 'result.json', cases[system])
    check(root, build)
    limits = ['No timing, recovery, physical display or package acceptance.',
              'Dynamic tags do not establish transitive or runtime-loaded dependencies.']
    if studio:
        limits.append('Injected Studio input. Audio not authorized; playback and lab_media excluded.')
    if profile == 'release':
        limits.append('Ordinary unstripped release; no independent source line recovery claimed.')
    else:
        limits.append('Separate symbols verified for main only. Not a Release or stack-unwind test.')
    if any(case['device']['software'] for case in cases.values()):
        limits.append('Software Vulkan, not hardware verification.')
    host = dict(kernel=platform.release(), libc=platform.libc_ver())
    save(root / 'report.json', dict(schema='cgpui.svg-linux/v1', status='experiment_only',
                                    host=host, build=build, cases=cases, limitations=limits))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='New evidence directory (existing parent)')
    parser.add_argument('--profile', choices=['release', 'dev-lines'], required=True)
    parser.add_argument('--system', choices=['x11', 'wayland', 'both'], required=True)
    parser.add_argument('--studio', action='store_true', help='Release only: 10 example smokes and Studio; '
                        'requires trusted CGPUI_PDFIUM and CGPUI_PDF_FIXTURE')
    args = parser.parse_args(argv)
    if sys.platform != 'linux' or platform.machine() != 'x86_64':
        parser.error('Requires native Linux x86_64 GCC and GNU binutils')
    if any(os.getenv(k) for k in ('LD_PRELOAD', 'GCC_EXEC_PREFIX', 'COMPILER_PATH', 'LIBRARY_PATH')):
        parser.error('Remove compiler/linker environment overrides before comparing')
    root = args.directory.absolute()
    try:
        run(root, args.profile, ('wayland', 'x11') if args.system == 'both' else (args.system,), args.studio)
    except (OSError, ValueError, KeyError, TypeError, StructError, subprocess.SubprocessError) as exc:
        print(f'ELF window trial failed: {exc}', file=sys.stderr)
        return 2
    print(root / 'report.json')
    return 0


if __name__ == '__main__':
    sys.exit(main())
