"""B4: inventory Studio and nine standalone Windows examples from one mcpp bin root."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import shutil
from struct import error as StructError, unpack_from
import subprocess
import sys

from size_tools import studio_build, studio_maps, studio_svg, windows
from size_tools.compare import pe_diff
from size_tools.studio_links import NAMES, SINGLES, check_imports, package

SCHEMA = 'cgpui.studio-pe/v1'


def artifact(root, name):
    path = root / package(name) / (name + '.exe')
    if not path.is_file() or path.resolve() != path:
        raise ValueError(f'Expected local mcpp artifact: {path}')
    return path


def machine(data, dll):
    # windows.sections already checked the PE signature and section table.
    header, = unpack_from('<I', data, 60)
    cpu, = unpack_from('<H', data, header + 4)
    flags, = unpack_from('<H', data, header + 22)
    if not cpu or not flags & 2 or bool(flags & 0x2000) != dll:
        raise ValueError('Expected a PE DLL' if dll else 'Expected a PE executable')
    return f'0x{cpu:04x}'


def report(root, pdfium=None, *, build=None):
    root = root.resolve(strict=True)
    binaries = {name: artifact(root, name) for name in NAMES}
    dumpbin = shutil.which('dumpbin.exe')
    if not dumpbin:
        raise ValueError('Run from a Visual Studio developer shell with dumpbin.exe on PATH')
    rows = {}
    for name, path in binaries.items():
        data = path.read_bytes()
        pe = windows.inspect(path, dumpbin)
        if data != path.read_bytes():
            raise ValueError(f'Artifact changed during inspection: {path}')
        cpu = machine(data, False)
        role = 'single' if name in SINGLES else ('empty' if name == 'lab_empty' else 'combined')
        row = rows[name] = dict(role=role, path=path.relative_to(root).as_posix(), machine=cpu,
                                exe_bytes=len(data), exe_sha256=sha256(data).hexdigest(), pe=pe)
        empty = rows['lab_empty']
        if cpu != empty['machine']:
            raise ValueError(f'Mixed PE architectures: {name}')
        row['delta_vs_empty_bytes'] = len(data) - empty['exe_bytes']
        row['pe_vs_empty'] = pe_diff(empty, row)

    studio = rows['lab_studio']
    evidence = {}
    limitation = 'Release and build freshness are caller-supplied, not verified from the bin directory.'
    if build is not None:
        if studio['machine'] != '0x8664':
            raise ValueError('Expected x64 PE files for Windows MSVC build')
        check_imports(rows)
        evidence['build'] = build
        limitation = ('Checked explicit mcpp object owners, link libraries and selected DLL exclusions. '
                      'Link inputs alone do not show retained code. Not a clean-room build.')
    singles = set().union(*(rows[n]['pe']['direct_imports'] for n in SINGLES))
    imports = set(studio['pe']['direct_imports'])
    combined = dict(added_imports_vs_union=sorted(imports - singles),
                    removed_imports_vs_union=sorted(singles - imports),
                    exe_delta_by_single_bytes={n: studio['exe_bytes'] - rows[n]['exe_bytes']
                                               for n in SINGLES})
    external = None
    if pdfium is not None:
        data = pdfium.read_bytes()
        windows.sections(data)
        if machine(data, True) != studio['machine']:
            raise ValueError('PDFium PE architecture differs from Studio')
        external = dict(filename=pdfium.name, file_bytes=len(data), sha256=sha256(data).hexdigest())
    return dict(**evidence, schema=SCHEMA, status='inventory_only', reference='lab_empty', consumers=rows,
                studio_vs_singles=combined, external_pdfium=external, limitations=[
                    limitation,
                    'EXE file bytes only. Example deltas are not additive or isolated component costs.',
                    'Direct PE imports are not a runtime directory, transitive DLLs or dynamic loads.',
                    'Optional PDFium is counted separately; identity, compatibility and licensing are not verified.',
                    'No historical baseline, performance checks, package validation or release acceptance.'])


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument('--bin', type=Path, help='Inventory only: existing mcpp Release bin directory')
    source.add_argument('--build', action='store_true', help='Build Release and check package and DLL isolation')
    parser.add_argument('--maps', type=Path, help='With --build: write verified MSVC maps to a new directory')
    parser.add_argument('--svg-trial', action='store_true',
                        help='With --maps: try two SVG archive layouts and run the SVG renderer tests')
    parser.add_argument('--pdfium', type=Path, help='Optional external PDFium DLL, never loaded')
    parser.add_argument('--output', type=Path, help='New JSON file; default: stdout')
    args = parser.parse_args(argv)
    try:
        if args.output and args.output.exists():
            raise FileExistsError(f'Output already exists: {args.output}')
        if args.build and not shutil.which('dumpbin.exe'):
            raise ValueError('Run from a Visual Studio developer shell with dumpbin.exe on PATH')
        if args.maps and not args.build:
            raise ValueError('--maps requires --build')
        if args.svg_trial and not args.maps:
            raise ValueError('--svg-trial requires --build and --maps')
        if args.maps and args.output and args.maps.resolve() == args.output.resolve():
            raise ValueError('Provide separate paths for the JSON file and map directory')
        linker = studio_maps.preflight(args.maps) if args.maps else None
        root, metadata = studio_build.build() if args.build else (args.bin, None)
        inventory = report(root, args.pdfium, build=metadata)
        if args.svg_trial:
            inventory['svg_archive_trial'] = studio_svg.trial(root, inventory, linker)
        if args.maps:
            inventory['maps'] = studio_maps.collect(root, inventory, args.maps, linker)
            inventory['limitations'].append(
                'Diagnostic map relinks match the original except PE timestamps. Function rows can '
                'share addresses or object names; they are not exclusive code sizes.')
        text = json.dumps(inventory, indent=2)
        if args.output:
            with args.output.open('x', encoding='utf-8') as stream:
                print(text, file=stream)
        else:
            print(text)
    except (OSError, subprocess.SubprocessError, KeyError, TypeError, ValueError, StructError) as exc:
        print(f'Studio inventory failed: {exc}', file=sys.stderr)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
