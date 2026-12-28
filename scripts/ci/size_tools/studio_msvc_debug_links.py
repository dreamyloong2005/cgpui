"""Isolate compiler-only and external-PDB costs; never run the linked desktop EXEs."""
import gzip
from hashlib import sha256

from . import studio_msvc_bundle as bundle
from .compare import pe_diff
from .studio_links import check_imports
from .studio_msvc_compare import archives
from .studio_msvc_files import digest, read
from .studio_msvc_link import link
from .studio_msvc_matrix import check_files
from .svg_targets import targets

MODES = ('release', 'pdb')


def difference(before, after):
    parts = pe_diff(before, after)
    delta = after['exe_bytes'] - before['exe_bytes']
    if (parts['added_imports'] or parts['removed_imports'] or
            sum(parts['section_delta_bytes'].values()) + parts['other_delta_bytes'] != delta):
        raise ValueError('Unmatched imports or PE size accounting')
    return dict(parts, exe_bytes=delta, zip_bytes=after['exe_zip_bytes'] - before['exe_zip_bytes'],
                normalized_zip_bytes=after['normalized_zip_bytes'] - before['normalized_zip_bytes'],
                same_normalized_pe=before['normalized_pe_sha256'] == after['normalized_pe_sha256'])


def measure(pair, source, output, linker, symbolizer):
    names = targets(True)[1]
    if pair.edges.keys() != names.keys() or pair.images.keys() != names.keys():
        raise ValueError('Expected all 14 Windows consumers')
    output.mkdir()
    (output / 'symbols').mkdir()
    for mode in MODES:
        (output / mode).mkdir()
        (output / 'diagnostics' / mode).mkdir(parents=True)
    programs, deltas = {}, {}
    for name, owner in names.items():
        raw = read(pair.directory / 'bin' / owner / (name + '.exe'))
        if sha256(raw).hexdigest() != pair.lines['build']['programs'][name]:
            raise ValueError(f'Changed CodeView executable: {name}')
        group = programs[name] = {}
        for mode in MODES:
            row = group[mode] = link(output, pair.directory, pair.edges[name], linker, symbolizer,
                                     name, mode, raw, line_source=source)
            exe = output / mode / (name + '.exe')
            sizes = archives(exe.name, read(exe))
            row['normalized_zip_bytes'] = sizes['normalized_zip_bytes']
            if any(row[key] != value for key, value in sizes.items()):
                raise ValueError('Inconsistent Windows archive measurements')
            diag = output / 'diagnostics' / mode
            row.update(log_sha256=digest(diag / (name + '.log')),
                       map_gz_sha256=digest(diag / (name + '.map.gz')))
        deltas[name] = dict(compiler=difference(pair.images[name], group['release']),
                            external_pdb=difference(group['release'], group['pdb']),
                            total=difference(pair.images[name], group['pdb']))
        print(name, 'EXE', group['pdb']['exe_bytes'], 'PDB', group['pdb']['pdb']['bytes'], flush=True)
    return programs, deltas


def verify(output, programs, source):
    check_files(output, programs, modes=MODES)
    if {f.name for f in (output / 'symbols').iterdir()} != {n + '.pdb' for n in programs}:
        raise ValueError('Unexpected files alongside external PDBs')
    if {f.name for f in (output / 'archives').iterdir()} != programs.keys():
        raise ValueError('Unexpected Windows archive set')
    for mode in MODES:
        check_imports({name: case[mode] for name, case in programs.items()})
    for name, group in programs.items():
        info = group['pdb']['pdb']
        packed = group['pdb']['archives']
        bundle.verify(output, name, packed, group['pdb']['exe_sha256'], info['sha256'])
        if (packed['runtime']['zip_bytes'] != group['pdb']['exe_zip_bytes']
                or packed['symbols']['bytes'] != info['bytes']):
            raise ValueError('Inconsistent runtime and symbol package sizes')
        count = 3 if name in ('lab_studio', 'lab_studio_probe') else 1
        if (info['source_lines'] is not True or info['missing_rejected'] is not True
                or len(info['locations']) != count or info['locations'].keys() != info['public_rvas'].keys()
                or any(info['public_rvas'][rva] != item['function']
                       or digest(source / item['source']) != item['source_sha256']
                       for rva, item in info['locations'].items())):
            raise ValueError(f'Unverified source-line coverage: {name}')
        for mode, item in group.items():
            diag = output / 'diagnostics' / mode
            mapping = read(diag / (name + '.map.gz'))
            if (digest(diag / (name + '.log')) != item['log_sha256']
                    or sha256(mapping).hexdigest() != item['map_gz_sha256']
                    or sha256(gzip.decompress(mapping)).hexdigest() != item['map_sha256']):
                raise ValueError(f'Changed diagnostic evidence: {mode}/{name}')
