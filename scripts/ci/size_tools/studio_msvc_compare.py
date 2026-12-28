"""Reject unmatched Studio builds before reporting savings against actual Release images."""
from hashlib import sha256
from io import BytesIO
from zlib import ZLIB_RUNTIME_VERSION

from . import windows
from .compare import pe_diff
from .consumers import single_executable
from .studio_links import NAMES, check_imports
from .studio_msvc_files import read, write
from .studio_msvc_source import PROFILES
from .studio_pe import normalized_image
from .svg_targets import targets

SAME = ('tools_sha256', 'all_commands_sha256', 'selected_commands_sha256',
        'languages', 'links_sha256', 'unique_objects', 'references')
PACKAGE = dict(contents='one EXE', format='zip', method='deflate-9', zlib=ZLIB_RUNTIME_VERSION)


def paired(runs, *, configure):
    if runs.keys() != set(PROFILES):
        raise ValueError('Incomplete compiler comparison')
    first = runs['release']
    names = set(NAMES[1:]) if configure else set(targets(True)[1])
    shared = ('source_sha256', 'cache', 'jobs') + (() if configure else ('mcpp', 'triple'))
    for profile, row in runs.items():
        build = row['build']
        if (build['profile'] != profile or build['configure_only'] is not configure
                or row['links_sha256'].keys() != names or any(row[k] != first[k] for k in SAME)
                or any(build[k] != first['build'][k] for k in shared)):
            raise ValueError(f'Unmatched Windows build: {profile}')
    for key in ('directory', 'commands_sha256', 'graph_sha256'):
        if len({r['build'][key] for r in runs.values()}) != len(runs):
            raise ValueError(f'Reused Windows build {key}')


def archives(name, raw):
    """Record actual distribution bytes separately from the timestamp-only control."""
    def length(data):
        with BytesIO() as stream:
            single_executable(stream, name, data)
            return stream.tell()

    control = normalized_image(raw)
    return dict(exe_bytes=len(raw), exe_sha256=sha256(raw).hexdigest(), exe_zip_bytes=length(raw),
                normalized_pe_sha256=sha256(control).hexdigest(), normalized_zip_bytes=length(control))


def stage(folder, profile, row, linker, *, verify_existing=False):
    build = row['build']
    if profile not in PROFILES or build['profile'] != profile or build['configure_only']:
        raise ValueError('Expected a full Windows profile')
    source = folder / 'source/target/x86_64-windows-msvc' / build['directory'] / 'bin'
    dest = folder / 'windows' / profile
    if not verify_existing:
        dest.mkdir(parents=True)
    items = {}
    for name, owner in targets(True)[1].items():
        exe = dest / (name + '.exe')
        raw = read(source / owner / exe.name)
        sizes = archives(exe.name, raw)
        if sizes['exe_sha256'] != build['programs'][name]:
            raise ValueError('Changed MSVC image before staging')
        if verify_existing:
            if read(exe) != raw:
                raise ValueError(f'Changed staged image: {profile}/{name}')
        else:
            write(exe, raw)
        items[name] = dict(sizes, pe=windows.inspect(exe, linker))
    check_imports(items)
    return items


def compare(runs, images):
    paired(runs, configure=False)
    names = targets(True)[1]
    if images.keys() != runs.keys() or any(items.keys() != names.keys() for items in images.values()):
        raise ValueError('Incomplete staged profiles')
    programs = {}
    for name in names:
        group = programs[name] = {}
        base = images['release'][name]
        for profile in PROFILES:
            item = images[profile][name]
            if (item['exe_sha256'] != runs[profile]['build']['programs'][name]
                    or item['pe']['direct_imports'] != base['pe']['direct_imports']):
                raise ValueError(f'Changed image or different direct dependencies: {name}/{profile}')
            # Reverse the B4 delta so all savings have the same sign: Release minus variant.
            parts = pe_diff(item, base)
            group[profile] = dict(item, exe_saved_bytes=base['exe_bytes'] - item['exe_bytes'],
                                  zip_saved_bytes=base['exe_zip_bytes'] - item['exe_zip_bytes'],
                                  normalized_zip_saved_bytes=base['normalized_zip_bytes'] - item['normalized_zip_bytes'],
                                  section_saved_bytes=parts['section_delta_bytes'],
                                  other_saved_bytes=parts['other_delta_bytes'])
    return programs
