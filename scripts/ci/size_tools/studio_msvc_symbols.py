"""Check exact MSVC MAP symbols against an isolated PE + external PDB, not a running process."""
from hashlib import sha256
import os
from pathlib import Path
import re
from struct import unpack_from
import subprocess
from tempfile import TemporaryDirectory

from .studio_pdb import verify_pdb
from .studio_pe import stamp_offsets
from .studio_symbols import PUBLICS, functions


def addresses(image, mapping, studio):
    wanted = [b'main']
    if studio:
        wanted.extend([b'?paint@DockHost@cgpui@@', b'?paint@Panels@studio@lab@@'])
    return public_addresses(image, mapping, wanted)


def public_addresses(image, mapping, wanted):
    """Take entry addresses from the linker's public table, never from the PDB under test."""
    stamp_offsets(image)
    # Exhaust the checked parser; a valid prefix is not a complete map.
    if not sum(1 for _ in functions(mapping)):
        raise ValueError('No functions in symbol map')
    header, = unpack_from('<I', image, 60)
    base, = unpack_from('<Q', image, header + 24 + 24)
    size, = unpack_from('<I', image, header + 24 + 56)
    bases = re.findall(rb'(?m)^ Preferred load address is ([0-9a-fA-F]{16})\s*$', mapping)
    if len(bases) != 1 or int(bases[0], 16) != base:
        raise ValueError('Inconsistent PE and MAP load addresses')
    found = {}
    public = False
    for line in mapping.splitlines():
        parts = line.split()
        if parts == PUBLICS:
            public = True
            continue
        if parts == [b'Static', b'symbols']:
            break
        if not public or len(parts) < 5 or parts[3] != b'f':
            continue
        for key in wanted:
            if not (parts[1] == key if key == b'main' else parts[1].startswith(key)):
                continue
            rva = int(parts[2], 16) - base
            if key in found or not 0 < rva < size:
                raise ValueError('Duplicate or invalid public function address')
            found[key] = (hex(rva), parts[1].decode('ascii'))
    if len(found) != len(wanted) or len({r for r, _ in found.values()}) != len(wanted):
        raise ValueError('Missing or aliased symbol probe')
    return dict(found[key] for key in wanted)


def isolated(tool, exe, image, pdb, samples, *, options=()):
    """Require an unresolved control first, then consult the matching external symbols."""
    if pdb.name != exe.with_suffix('.pdb').name:
        raise ValueError('Expected the PDB named after the executable')
    data = pdb.read_bytes()
    identity = verify_pdb(image, data, exe.with_suffix('.pdb').name)
    # Never inherit a symbol server, cache or user-supplied symbolizer options.
    env = dict(os.environ, _NT_SYMBOL_PATH='', _NT_ALT_SYMBOL_PATH='', DEBUGINFOD_URLS='',
               LLVM_SYMBOLIZER_OPTS='')
    args = [tool, '--relative-address', '--obj=' + exe.name, '--no-demangle', *options, *samples]
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root / exe.name).write_bytes(image)
        missing = subprocess.run(args, cwd=root, env=env, capture_output=True, timeout=30)
        if (not missing.returncode or missing.stdout or pdb.name.encode() not in missing.stderr
                or b'no such file or directory' not in missing.stderr.lower()):
            raise ValueError('Expected an unresolved external PDB in an empty symbol directory')
        (root / pdb.name).write_bytes(data)
        result = subprocess.run(args, cwd=root, env=env, capture_output=True, timeout=30, check=True)
    rows = result.stdout.decode('utf-8').replace('\r\n', '\n').strip().split('\n\n')
    if result.stderr or len(rows) != len(samples):
        raise ValueError(f'Unexpected PDB resolution for {exe.name}')
    metadata = dict(identity, bytes=len(data), sha256=sha256(data).hexdigest(), public_rvas=samples,
                    missing_rejected=True)
    return metadata, [row.splitlines() for row in rows]


def lookup(tool, exe, image, mapping, pdb):
    # These Release objects have no compiler debug info. Do not count a
    # linker public symbol lookup as a recovered source line or crash stack.
    samples = addresses(image, mapping, exe.stem in ('lab_studio', 'lab_studio_probe'))
    metadata, rows = isolated(tool, exe, image, pdb, samples)
    if rows != [[s, '??:0:0'] for s in samples.values()]:
        raise ValueError(f'Unexpected PDB resolution for {exe.name}')
    return dict(metadata, source_lines=False)
