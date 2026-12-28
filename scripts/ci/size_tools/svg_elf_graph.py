"""Read explicit GCC links. No replay of Ninja commands or free-form linker flags."""
from collections import Counter
from pathlib import Path
import re

from .image_codec_links import check_codec_layout, codec_owners
from .media_http_policy import reject_range_object
from .studio_elf_profiles import CANDIDATES
from .studio_links import COMMON, check_map_archive, expected
from .studio_ninja import bindings
from .studio_svg import groups
from .svg_elf_symbols import ENTRIES
from .svg_targets import PROBES, STUDIO, targets

PULSE_DEVICES, MJPEG = 'cgpui_media-pulse-devices', 'cgpui_media-mjpeg'
MEDIA_INPUTS = {PULSE_DEVICES: ('pulse/pulse_devices.o', 'pulse/pulse_watch.o'),
                MJPEG: ('mjpeg/jpeg_frame.o', 'mjpeg/jpeg_scan.o', 'mjpeg/mjpeg.o')}
MEDIA_LEAVES = {path.split('/')[-1] for inputs in MEDIA_INPUTS.values() for path in inputs}
OWNERS = set(('cgpui_app cgpui_core cgpui_ui cgpui_platform cgpui_platform-linux-atspi '
              'cgpui_platform-linux-x11 cgpui_platform-linux-wayland cgpui_renderer cgpui_renderer-vulkan '
              'vendor_lunasvg vendor_plutovg cgpui_tests-svg-windows').split())
LIBS = set(('harfbuzz fontconfig freetype vulkan xcb wayland-client m wayland-cursor dbus-1 xkbcommon '
            'xkbcommon-x11 xcb-xkb xcb-cursor').split())


def link_flags(local, directory, sdk, profile, name):
    if local.keys() - {'ldflags', 'unit_ldflags', 'c_ldflags'}:
        raise ValueError('Unexpected ELF link binding')
    prefix = ['--sysroot=/', '-Wl,--sysroot=/', '-Wl,--dynamic-linker=/lib64/ld-linux-x86-64.so.2',
              '-L/usr/lib64', '-Wl,-rpath,/usr/lib64', f'-specs={directory}/mcpp-clean-link.specs']
    if variant := CANDIDATES.get(profile):
        prefix.append('-Wl,--gc-sections')
    lines = profile == 'dev-lines' or variant
    suffix = (['-gz=zlib'] if lines else []) + ['-static-libstdc++', '-Wl,--disable-new-dtags']
    if variant and variant.lto:
        suffix.insert(0, '-flto')
    flags = local.get('ldflags', '').split() + local.get('unit_ldflags', '').split()
    if flags[:len(prefix)] != prefix or flags[-len(suffix):] != suffix:
        raise ValueError('Unexpected GCC linker settings')
    libraries = flags[len(prefix):-len(suffix)]
    allowed = {f'-l{lib}' for lib in LIBS}
    if name in ('lab_dock', 'lab_studio', STUDIO):
        allowed.add('-lxcb-randr')
    if name in ('lab_pdf', 'lab_media', 'lab_studio', STUDIO):
        allowed.add('-ldl')
    if sdk and f'-L{sdk}/lib' in libraries:
        allowed.add(f'-L{sdk}/lib')
    if set(libraries) != allowed:
        raise ValueError('Unexpected ELF libraries or linker arguments')
    return flags


def owners(name):
    if name in ENTRIES:
        return OWNERS
    # Reuse the component isolation policy, replacing only platform packages.
    modules = expected('lab_studio' if name == STUDIO else name) - COMMON - {'cgpui_media-win32', 'cgpui_media-xaudio'}
    if name in ('lab_media', 'lab_studio', STUDIO):
        modules |= {'cgpui_media-avi', MJPEG, 'cgpui_media-pulse'}
    if name == 'lab_media':
        modules |= {'cgpui_media-sndfile', PULSE_DEVICES}
    return (OWNERS - {'cgpui_tests-svg-windows'}) | modules | ({'cgpui_tests-studio'} if name == STUDIO else set())


def objects(name, paths):
    counts, own, media = Counter(), [], {owner: [] for owner in MEDIA_INPUTS}
    for path in paths:
        match = re.fullmatch(r'obj/([\w-]+)/[a-f0-9]{8}/(?:[\w-]+/)*[\w-]+\.o', path, re.ASCII)
        if not match:
            raise ValueError(f'Invalid ELF object: {path}')
        reject_range_object(name, path)
        if match[1] in media:
            media[match[1]].append(path.rpartition('/src/media/')[-1])
        elif '/src/media/mjpeg/' in path or path.rsplit('/', 1)[-1] in MEDIA_LEAVES:
            raise ValueError(f'{name}: misplaced optional media input: {path}')
        counts[match[1]] += 1
        if match[1] == 'cgpui_tests-svg-windows':
            own.append(Path(path).name)
    if set(counts) != owners(name) | codec_owners(name, paths, 'o') or len(set(paths)) != len(paths):
        raise ValueError(f'Unexpected ELF inputs for {name}')
    for owner in media.keys() & counts.keys():
        if tuple(sorted(media[owner])) != MEDIA_INPUTS[owner]:
            raise ValueError(f'{name}: unexpected {owner} inputs: {media[owner]}')
    check_map_archive(name, paths)
    if name in ENTRIES:
        entry = Path(ENTRIES[name]).with_suffix('.o').name
        if sorted(own) != sorted([entry, 'window.o', 'trace.o']):
            raise ValueError(f'Unexpected probe entry point: {name}')
    return dict(counts)


def gcc_links(graph, directory, sdk, profile, outputs):
    edges, libraries, lines = {}, {}, graph.splitlines()
    paths = {f'bin/{folder}/{n}': n for n, folder in outputs.items()}
    tail = '$cxx @$out.rsp -o $out $ldflags $unit_ldflags -Wl,--dependency-file=$out.d'.split()
    valid_rule = False
    for i, line in enumerate(lines):
        if line.startswith(('include ', 'subninja ')):
            raise ValueError('Expected a self-contained Ninja graph')
        if line == 'rule cxx_link':
            rule = bindings(lines, i + 1)
            if (valid_rule or rule['command'].split()[-len(tail):] != tail
                    or rule.get('rspfile') != '$out.rsp' or rule.get('rspfile_content') != '$in_newline'):
                raise ValueError('Unsupported GCC link rule')
            valid_rule = True
        if not line.startswith('build bin/'):
            continue
        words = line.split()
        if not (name := paths.get(words[1].rstrip(':'))):
            continue
        if not valid_rule or name in edges or words[2:4] != [':', 'cxx_link']:
            raise ValueError('Invalid or duplicate ELF link')
        edges[name] = words[4:]
        libraries[name] = link_flags(bindings(lines, i + 1), directory, sdk, profile, name)
    if edges.keys() != outputs.keys():
        raise ValueError('Missing ELF links')
    counts = {name: objects(name, inputs) for name, inputs in edges.items()}
    check_codec_layout(counts)
    return edges, libraries, counts


def parse(graph, directory, sdk, profile, studio=False):
    edges, libraries, counts = gcc_links(graph, directory, sdk, profile, targets(studio, media=False)[1])
    bitmap, vector = PROBES['bitmap'], PROBES['svg']

    def common(name):
        entry = '/' + Path(ENTRIES[name]).stem + '.o'
        return [p.removesuffix(entry) if p.startswith('obj/cgpui_tests-svg-windows/') else p for p in edges[name]]

    if common(bitmap) != common(vector) or libraries[bitmap] != libraries[vector]:
        raise ValueError('Probe links must differ only by entry point')
    members = groups(edges[vector])['with_handlers']
    if any(groups(inputs)['with_handlers'] != members for inputs in edges.values()):
        raise ValueError('Expected identical SVG inputs in each link')
    return edges, libraries, members, counts
