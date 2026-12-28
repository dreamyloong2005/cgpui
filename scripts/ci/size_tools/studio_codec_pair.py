"""Compare two already validated Release graphs without masking other dependency changes."""
from pathlib import Path
import os

from .compare import pe_diff
from .image_codec_links import LEAF, STEMS, codec_owners
from .studio_msvc_commands import normalized

MANIFESTS = {'mcpp.toml', 'packages/media-mjpeg/mcpp.toml', 'packages/renderer/mcpp.toml',
             'packages/image-codec/mcpp.toml'}
UNITS = {f'src/renderer/{stem}.cpp' for stem in STEMS}
SVG = {flag for vendor in ('lunasvg', 'plutovg')
       for flag in (f'-I@/third_party/{vendor}/include', f'-D{vendor.upper()}_BUILD_STATIC')}


def sources(before, after):
    changed = {name for name in before.keys() | after.keys() if before.get(name) != after.get(name)}
    if (changed != MANIFESTS or after.keys() - before.keys() != {'packages/image-codec/mcpp.toml'}
            or before.keys() - after.keys()):
        raise ValueError('Expected only the four reviewed image codec manifest changes')


def _options(args, root, build):
    # A dependency contributes its own spelling of ../../include. Ignore only
    # repeated searches of that same directory, keeping the first position.
    result = []
    for arg in args:
        if arg.startswith('-I'):
            path = Path(os.path.normpath(arg[2:]))
            if path.is_relative_to(root):
                arg = '-I@/' + path.relative_to(root).as_posix()
            if arg == '-I@/include' and arg in result:
                continue
        elif arg == str(build / 'ifc.cache'):
            arg = '@target/ifc.cache'
        result.append(arg)
    return result


def _units(root, database, owner):
    units = {}
    for row in database:
        build = Path(row['directory'])
        source = Path(os.path.normpath(row['file'])).relative_to(root).as_posix()
        obj = normalized(Path(row['output']).relative_to(build).as_posix())
        if source in units:
            raise ValueError(f'Duplicate translation unit: {source}')
        flags = _options(row['arguments'][:-4], root, build)
        if source in UNITS:
            leaf = Path(source).with_suffix('.obj').as_posix()
            if obj != f'obj/{owner}/__ws/{leaf}':
                raise ValueError(f'Incorrect codec object owner: {source}')
            obj = leaf
            if owner != LEAF:
                if any(flags.count(flag) != 1 for flag in SVG):
                    raise ValueError(f'Unexpected embedded SVG options: {source}')
                flags = [flag for flag in flags if flag not in SVG]
        units[source] = obj, flags
    if not UNITS <= units.keys():
        raise ValueError('Missing image codec translation unit')
    return units


def compilations(before, after):
    a, b = _units(*before, 'cgpui_renderer'), _units(*after, LEAF)
    for source in a.keys() | b.keys():
        if a.get(source) != b.get(source):
            raise ValueError(f'Unmatched compilation: {source}')


def _order(name, edge, owner):
    if codec_owners(name, edge.objects, 'obj') != ({LEAF} if owner == LEAF else set()):
        raise ValueError(f'Wrong codec layout for {name}')
    moved = {f'obj/{owner}/__ws/src/renderer/{s}.obj' for s in STEMS}
    remaining, positions = [], []
    for index, raw in enumerate(edge.objects):
        obj = normalized(raw)
        if obj in moved:
            positions.append((Path(obj).stem, index))
        else:
            remaining.append(obj)
    return remaining, positions


def links(before, after):
    if not before or before.keys() != after.keys():
        raise ValueError('Unmatched program sets')
    result = {}
    for name, edge in before.items():
        left, a = _order(name, edge, 'cgpui_renderer')
        right, b = _order(name, after[name], LEAF)
        if (left != right or edge.libraries != after[name].libraries
                or [s for s, _ in a] != [s for s, _ in b]):
            raise ValueError(f'Unmatched ordered link inputs: {name}')
        result[name] = dict(objects=len(edge.objects), embedded=[i for _, i in a], split=[i for _, i in b])
    return result


def restore_order(objects, positions):
    """Use only split objects, moving the pair back to its embedded slots."""
    remaining = [obj for i, obj in enumerate(objects) if i not in positions['split']]
    for old, new in zip(positions['embedded'], positions['split'], strict=True):
        remaining.insert(old, objects[new])
    return remaining


def delta(base, split, control):
    change = pe_diff(base, split)
    reordered = pe_diff(base, control)
    if any(row['added_imports'] or row['removed_imports'] for row in (change, reordered)):
        raise ValueError('Changed direct imports in image codec trial')
    return dict(exe_delta_bytes=split['exe_bytes'] - base['exe_bytes'],
                zip_delta_bytes=split['exe_zip_bytes'] - base['exe_zip_bytes'],
                normalized_zip_delta_bytes=split['normalized_zip_bytes'] - base['normalized_zip_bytes'],
                same_normalized_pe=base['normalized_pe_sha256'] == split['normalized_pe_sha256'],
                reordered_delta_bytes=control['exe_bytes'] - base['exe_bytes'],
                reordered_matches_embedded=base['normalized_pe_sha256'] == control['normalized_pe_sha256'],
                pe_delta=change, reordered_pe_delta=reordered)
