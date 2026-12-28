"""Verify source lines at independent public MAP addresses, not a crash or stack unwind."""
from hashlib import sha256
import os
from pathlib import Path
import re

from .studio_msvc_files import read
from .studio_msvc_symbols import addresses, isolated
from .svg_targets import MEMBER, PROBES, STUDIO, targets


def _entry(program, symbol):
    if symbol == 'main':
        paths = {'lab_empty': 'examples/component_lab/empty.cpp', STUDIO: 'tests/studio/native.cpp',
                 PROBES['bitmap']: f'{MEMBER}/bitmap.cpp', PROBES['svg']: f'{MEMBER}/vector.cpp'}
        return paths.get(program, f'examples/{program[4:]}/main.cpp'), 'int main('
    if symbol.startswith('?paint@DockHost@cgpui@@'):
        return 'src/dock/paint.cpp', 'void DockHost::paint('
    if symbol.startswith('?paint@Panels@studio@lab@@'):
        return 'examples/studio/paint.cpp', 'void Panels::paint('
    raise ValueError('Unknown MSVC source-line probe')


def _in_body(lines, signature, number):
    # The reviewed entries start in column one. In the desktop examples
    # with two platform-specific mains, the Windows declaration comes first.
    start = next((i for i, line in enumerate(lines, 1) if line.startswith(signature)), None)
    if start is None or not start <= number <= len(lines):
        return False
    stop = next((i for i, line in enumerate(lines[start:], start + 1)
                 if line.startswith(('}', '#else', '#elif', signature))), None)
    if stop is None or number >= stop or not any(s.rstrip().endswith('{') for s in lines[start - 1:start + 1]):
        return False
    text = lines[number - 1].strip()
    return bool(text) and not text.startswith(('#', '//', '/*', 'using '))


def _location(source, program, symbol, row):
    relative, signature = _entry(program, symbol)
    if len(row) != 2 or row[0] != symbol:
        raise ValueError(f'Expected exact PDB symbol for {program}: {symbol}')
    match = re.fullmatch(r'(.+):([1-9][0-9]*):([0-9]+)', row[1])
    # mcpp command lines may spell the source via packages/dock/../../src.
    # Compare the whole normalized path; never open a path from the PDB.
    expected = source / relative
    if not match or Path(os.path.normpath(match[1].replace('\\', '/'))) != expected:
        raise ValueError(f'Expected source location in {relative} for {program}')
    data = read(expected)
    number, column = int(match[2]), int(match[3])
    if not _in_body(data.decode('utf8').splitlines(), signature, number):
        raise ValueError(f'Unexpected function location in {relative}:{number} for {program}')
    return dict(function=symbol, source=relative, line=number, column=column, source_sha256=sha256(data).hexdigest())


def lookup(tool: Path, exe: Path, image: bytes, mapping: bytes, pdb: Path, source: Path) -> dict:
    """The caller verifies build provenance, source digests and that /Z7 was effective."""
    if (exe.suffix != '.exe' or exe.stem not in targets(True)[1] or not source.is_absolute()
            or source.resolve(strict=True) != source or not source.is_dir()):
        raise ValueError('Expected a desktop trial executable and its original source root')
    samples = addresses(image, mapping, exe.stem in ('lab_studio', STUDIO))
    metadata, rows = isolated(tool, exe, image, pdb, samples, options=('--no-inlines',))
    locations = {rva: _location(source, exe.stem, symbol, row)
                 for (rva, symbol), row in zip(samples.items(), rows, strict=True)}
    return dict(metadata, source_lines=True, locations=locations)
