"""Factorial Linux trial: explicit objects vs archive, with and without section GC."""
from hashlib import sha256
import os
from pathlib import Path
import subprocess
from time import perf_counter_ns

from . import elf_dynamic
from .media_http_policy import check_transport
from .svg_elf_build import build
from .svg_elf_size import footprint
from .svg_elf_symbols import build_id, sections, split, tool
from .svg_targets import PROBES

VARIANTS = {'direct': (False, False), 'archive': (True, False),
            'gc': (False, True), 'gc_archive': (True, True)}


def dynamic(output):
    tags = elf_dynamic.tags(output)
    check_transport('ELF consumer', elf_dynamic.needed(tags))
    return tags


def pulled(trace, archive, members, vector):
    """GNU ld -t -t prints (archive)member only for extracted objects."""
    prefix = f'({archive})'
    lines = trace.splitlines()
    selected = [s[len(prefix):] for s in lines if s.startswith(prefix)]
    expected = {'svg_rasterization_lunasvg.o', 'lunasvg.o', 'graphics.o'}
    wrong_group = not expected <= set(selected) if vector else bool(selected)
    if (lines.count(str(archive)) != 1 or len(selected) != len(set(selected))
            or not set(selected) <= {Path(path).name for path in members}
            or wrong_group):
        raise ValueError('Unexpected SVG archive extraction')
    return selected


def relink(directory, root, source, objects, flags, archive, members, profile, variant):
    grouped, collect = VARIANTS[variant]
    folder = root / variant
    exe = folder / source.name
    trace = exe.with_suffix('.link')
    inputs = [o for o in objects if o not in members] + [archive] if grouped else objects
    extra = ['-Wl,--gc-sections'] if collect else []
    with trace.open('xb') as log:
        start = perf_counter_ns()
        subprocess.run(['/usr/bin/g++', *inputs, '-o', exe, *flags, *extra, '-Wl,-t,-t'],
                       cwd=directory, stdout=log, check=True, timeout=180, env=dict(os.environ, LC_ALL='C'))
        elapsed = perf_counter_ns() - start
    extracted = pulled(trace.read_text('utf8'), archive, members, source.name == PROBES['svg']) if grouped else []
    raw = exe.read_bytes()
    if variant == 'direct' and raw != source.read_bytes():
        raise ValueError(f'Baseline relink differs from mcpp: {source.name}')
    parts = sections(raw)
    row = dict(link_ns=elapsed, extracted=extracted, text_bytes=len(parts[b'.text']),
               linked_bytes=len(raw), linked_sha256=sha256(raw).hexdigest())
    if profile == 'dev-lines':
        row.update(split(exe, root / 'symbols' / variant))
    else:
        # Ordinary Release has no line tables. Do not label it symbolized.
        row.update(exe_bytes=len(raw), exe_sha256=row['linked_sha256'], build_id=build_id(parts))
    row['dynamic'] = dynamic(tool('readelf', '-Wd', exe).decode('utf8'))
    row.update(footprint(exe.read_bytes(), source.name))
    return row


def stage(root, profile, studio):
    directory, files, edges, flags, metadata = build(profile, studio)
    members = metadata['archive_members']
    archive = root / 'libsvg.a'
    subprocess.run(['ar', 'rcsD', archive, *members], cwd=directory, check=True, timeout=60)
    if tool('ar', 't', archive).decode().splitlines() != [Path(m).name for m in members]:
        raise ValueError('Archive member list changed')
    for variant in VARIANTS:
        (root / variant).mkdir()
        if profile == 'dev-lines':
            (root / 'symbols' / variant).mkdir(parents=True)
    programs = {}
    for name, source in files.items():
        tags = dynamic(tool('readelf', '-Wd', source).decode('utf8'))
        rows = {}
        for variant in VARIANTS:
            row = relink(directory, root, source, edges[name], flags[name], archive, members, profile, variant)
            if row['dynamic'] != tags:
                raise ValueError(f'ELF dependencies or search paths changed: {variant}/{name}')
            rows[variant] = row
            row['delta_bytes'] = row['exe_bytes'] - rows['direct']['exe_bytes']
        if (rows['archive']['extracted'] != rows['gc_archive']['extracted']
                or rows['direct']['linked_sha256'] != sha256(source.read_bytes()).hexdigest()):
            raise ValueError('Changed archive extraction or mcpp baseline')
        programs[name] = rows
    if metadata['graph_sha256'] != sha256((directory / 'build.ninja').read_bytes()).hexdigest():
        raise ValueError('mcpp graph changed during relink')
    return dict(metadata, programs=programs, archive_sha256=sha256(archive.read_bytes()).hexdigest())
