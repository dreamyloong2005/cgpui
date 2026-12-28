"""Bind the private two-source probe to its exact compiler, archive edge and Ninja actions."""
from hashlib import sha256
from pathlib import Path
import re

from .studio_msvc_commands import index, normalized
from .studio_msvc_files import read
from .studio_ninja import bindings, check_toolchain

SOURCES = ('studio_crash_probe.cpp', 'studio_crash_unwind.cpp')
ARCHIVE = 'bin/probe/probe_objects.lib'


def _actions(history, keys):
    header, *rows = history.decode('utf8').splitlines()
    if header not in ('# ninja log v6', '# ninja log v7'):
        raise ValueError('Unknown probe Ninja log format')
    pending = set(keys)
    end = 0
    for row in rows:
        start, finish, stamp, name, command = row.split('\t')
        if not name.endswith(('.obj', '.lib', '.exe')):
            continue  # Ignore mcpp's separate module scan phase.
        if (name not in pending or (name == ARCHIVE) != (len(pending) == 1)
                or not end <= int(start) < int(finish) or not stamp.isdigit()
                or not re.fullmatch('[a-fA-F0-9]{1,16}', command)):
            raise ValueError('Unexpected or out-of-order probe action')
        pending.remove(name)
        end = int(finish)
    if pending:
        raise ValueError('Incomplete probe build history')


def inspect(root, include, linker, target, commands, graph, history):
    if not isinstance(commands, list) or len(commands) != len(SOURCES):
        raise ValueError('Expected exactly two probe compilations')
    index(commands)  # Validate unambiguous arguments, input and output spellings.
    compiler = linker.with_name('cl.exe')
    flags = ['/std:c++latest', '/Z7', '/nologo', '/EHsc', '/utf-8', '/MT',
             '/ifcSearchDir', str(target / 'ifc.cache'), '/O2', '/DNDEBUG']
    unit = ['/Zc:__cplusplus', '-D__MCPP_TARGET_WINDOWS__=1']
    records = {}
    for name in SOURCES:
        source = root / 'probe' / name
        row, = [r for r in commands if Path(r['file']) == source]
        out = Path(row['output'])
        key = out.relative_to(target).as_posix()
        if (normalized(key) != f'obj/trial_probe/{source.stem}.obj' or Path(row['directory']) != target
                or row['arguments'][:-4] != [str(compiler), '-I' + str(include), *flags, *unit]):
            raise ValueError(f'Unmatched probe compilation: {name}')
        raw = read(out)
        records[key] = dict(bytes=len(raw), language='c++', sha256=sha256(raw).hexdigest())
    check_toolchain(graph, linker)
    lines = graph.replace('$:', ':').replace('$ ', ' ').replace('$$', '$').splitlines()
    actual, = [line.partition('=')[2].strip() for line in lines if re.match(r'\s*cxxflags\s*=', line)]
    if actual != ' '.join([*flags[:7], f'"{flags[7]}"', *flags[8:]]):
        raise ValueError('Unexpected probe compiler flags')
    edges = [i for i, line in enumerate(lines) if ' : cxx_object ' in line]
    if len(edges) != len(SOURCES):
        raise ValueError('Unexpected probe object count')
    for key, name in zip(records, SOURCES, strict=True):
        prefix = f'build {key} : cxx_object {(root / "probe" / name).as_posix()} | '
        pos, = [i for i in edges if lines[i].startswith(prefix)]
        local = bindings(lines, pos + 1)
        if (set(local) != {'dyndep', 'local_includes', 'unit_cxxflags'}
                or local['local_includes'] != f'"/I{include.as_posix()}"'
                or local['unit_cxxflags'] != ' '.join(unit)):
            raise ValueError('Unexpected probe compilation bindings')
    archive, = [line for line in lines if ' : cxx_archive ' in line or ' : cxx_link ' in line]
    prefix = f'build {ARCHIVE} : cxx_archive '
    if not archive.startswith(prefix) or sorted(archive[len(prefix):].split()) != sorted(records):
        raise ValueError('Unexpected probe archive inputs')
    _actions(history, (*records, ARCHIVE))
    return records
