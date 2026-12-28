"""Repeat ship-linux or benchmark the GCC Studio optimization matrix against Release."""
import argparse
from pathlib import Path
import platform
import subprocess
import sys

from size_tools.studio_elf_bundle import resources
from size_tools.studio_elf_compare import PROFILES, common, compare, repeatable
from size_tools.studio_elf_compile import check_environment, compile_clean
from size_tools.studio_elf_link import stage
from size_tools.studio_elf_runtime import exercise
from size_tools.studio_elf_source import check, prepare, validate_destination
from size_tools.studio_elf_profiles import MATRIX
from size_tools.studio_elf_trials import benchmark, report, save
from size_tools.svg_native import fixture_files

PDF = ('CGPUI_PDFIUM', 'CGPUI_PDF_FIXTURE')


def evaluate(root, directory, systems, pdfium, document, matrix=None):
    """Private continuation of run(). There is no command to execute an existing build."""
    directory.mkdir()
    runs = {}
    external = resources(pdfium, document)
    profiles = MATRIX if matrix else PROFILES
    for name, profile in profiles.items():
        output = directory / name
        print(f'Link and inspect: {name}', flush=True)
        runs[name] = stage(root / name, output, profile, pdfium, document, matched_only=bool(matrix))
        save(output / 'stage.json', runs[name])
    common(runs, profiles)
    if not matrix:
        repeatable(runs['first'], runs['repeat'])
    for name, row in runs.items():
        output = directory / name
        print(f'Exercise: {name}', flush=True)
        row['runtime'] = exercise(output, row, systems, root / name / 'source', pdfium, document)
        if check(root / name) != row['build']['source_sha256'] or resources(pdfium, document) != external:
            raise ValueError('Changed sources or resources during trial')
        save(output / 'runtime.json', row['runtime'])
    if matrix:
        result = benchmark(directory, runs, systems, pdfium, document, *matrix)
    else:
        result = report(runs, systems)
        result['summary'] = compare(runs, systems)
    save(directory / 'report.json', result)


def run(root, jobs, systems, prepare_only, matrix=None):
    validate_destination(root)
    check_environment()
    if prepare_only:
        prepare(root)
        return root / 'source/mcpp.toml'
    inputs = fixture_files(PDF)
    pdfium, document = (Path(inputs[key]) for key in PDF)
    resources(pdfium, document)
    root.mkdir()
    profiles = MATRIX if matrix else PROFILES
    if len({prepare(root / name, profile if profile != 'release' else 'ship-linux')
            for name, profile in profiles.items()}) != 1:
        raise ValueError('Changed workspace between snapshots')
    for name, profile in profiles.items():
        print(f'Build {name}: {profile}', flush=True)
        compile_clean(root / name, profile, jobs)
    if matrix:
        evaluate(root, root / 'evidence', systems, pdfium, document, matrix)
    else:
        evaluate(root, root / 'evidence', systems, pdfium, document)
    return root / 'evidence/report.json'


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='New Linux directory with an existing parent')
    parser.add_argument('--jobs', type=int, choices=range(1, 17), default=2)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--system', choices=['x11', 'wayland', 'both'],
                      help='Run the experiment with trusted CGPUI_PDFIUM and CGPUI_PDF_FIXTURE')
    mode.add_argument('--prepare-only', action='store_true', help='Only stage one workspace and preset')
    parser.add_argument('--matrix', action='store_true', help='Compare Release, O2, Os, Oz and Os with LTO')
    parser.add_argument('--launches', type=int, help='Per variant and system in matrix mode (default 30)')
    parser.add_argument('--scenarios', type=int, help='Per variant and system in matrix mode (default 30)')
    args = parser.parse_args(argv)
    counts = args.launches, args.scenarios
    if (args.matrix and args.prepare_only) or (not args.matrix and counts != (None, None)):
        parser.error('Timing options require --matrix and --system')
    if any(n is not None and not 1 <= n <= 1000 for n in counts):
        parser.error('Expected 1..1000 trials per program')
    matrix = (args.launches or 30, args.scenarios or 30) if args.matrix else None
    if sys.platform != 'linux' or platform.machine() != 'x86_64':
        parser.error('Requires Linux x86_64, GCC, GNU binutils and GDB')
    systems = ('wayland', 'x11') if args.system == 'both' else (args.system,)
    try:
        print(run(args.directory.absolute(), args.jobs, systems, args.prepare_only, matrix))
    except (ValueError, TypeError, KeyError, OSError, subprocess.SubprocessError) as error:
        print(f'Studio Linux trial failed: {error}', file=sys.stderr)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
