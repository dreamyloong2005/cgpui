"""B1 isolation of explicit mcpp inputs, not an estimate of retained code bytes."""
from collections import Counter
from dataclasses import dataclass
import re

from .image_codec_links import codec_links, codec_owners
from .media_http_policy import check_transport, reject_range_object
from .studio_ninja import link_edges

COMMON = frozenset({
    'cgpui_core', 'cgpui_platform', 'cgpui_platform-win32', 'cgpui_app', 'cgpui_ui',
    'cgpui_renderer', 'cgpui_renderer-dx12', 'cgpui_renderer-vulkan',
    'cgpui_renderer-windows', 'cgpui_renderer-win32-composition',
    'vendor_lunasvg', 'vendor_plutovg',
})
SINGLES = {
    'lab_dock': {'dock'},
    'lab_data_grid': {'data-grid', 'viewport'},
    'lab_charts': {'charts', 'raster'},
    'lab_dates': {'dates'},
    'lab_markdown': {'markdown'},
    'lab_pdf': {'pdf', 'pdfium', 'resources'},
    'lab_maps': {'maps', 'maps-archive', 'example-maps-scene', 'resources', 'raster'},
    'lab_media': {'media', 'media-win32', 'media-xaudio', 'media-player'},
    'lab_scene3d': {'scene3d', 'scene-pass'},
}
NAMES = ('lab_empty', *SINGLES, 'lab_studio')
SYSTEM_LIBS = frozenset(('shell32 user32 gdi32 imm32 ole32 oleaut32 dwrite uiautomationcore '
                         'uuid dwmapi uxtheme dcomp advapi32 d3d12 dxgi dxguid d3d11').split())
PLAYERS = ('lab_media', 'lab_studio')


def package(name):
    return 'component-lab' if name == 'lab_empty' else 'example-' + name[4:].replace('_', '-')


def expected(name):
    owners = {package(name)}
    if name == 'lab_studio':
        owners.update(*SINGLES.values())
        owners.remove('maps-archive')  # Studio uses the map scene, not the CLI ZIP provider.
        owners.update(package(n) for n in SINGLES if n not in ('lab_media', 'lab_dates', 'lab_maps'))
    elif name != 'lab_empty':
        owners.update(SINGLES[name])
    return COMMON | {'cgpui_' + owner for owner in owners}


def expected_libraries(name):
    libs = set(SYSTEM_LIBS)
    if name in PLAYERS:
        libs.update({'mfplat', 'mfreadwrite', 'mfuuid', 'xaudio2'})
    if name in ('lab_dock', 'lab_studio'):
        libs.add('shcore')
    return {lib + '.lib' for lib in libs}


@dataclass
class Link:
    objects: list[str]
    libraries: list[str]
    owners: dict[str, int]


def check_map_archive(name, inputs):
    stems = []
    for path in inputs:
        if '/src/maps_vector/' in path.lower() or '/src/maps_http/' in path.lower():
            raise ValueError(f'{name}: unexpected optional map source object: {path}')
        owner = path.split('/', 2)[1]
        stem = path.rsplit('/', 1)[1].rsplit('.', 1)[0].lower()
        if owner == 'cgpui_maps-archive':
            stems.append(stem)
        elif owner == 'cgpui_maps' and stem.startswith('archive'):
            raise ValueError(f'{name}: archive object in base maps package: {path}')
    if sorted(stems) != (['archive', 'archive_index'] if name == 'lab_maps' else []):
        raise ValueError(f'{name}: unexpected map archive inputs {stems}')


def validate_link(name, inputs, flags, allowed):
    counts = Counter()
    for obj in inputs:
        match = re.fullmatch(r'obj/([a-zA-Z0-9_-]+)/(?:[a-zA-Z0-9_-]+/)*[a-zA-Z0-9_.-]+\.obj', obj)
        if not match:
            raise ValueError(f'Unsupported link input for {name}: {obj}')
        reject_range_object(name, obj)
        counts[match[1]] += 1
    allowed = allowed | codec_owners(name, inputs, 'obj')
    if set(counts) != allowed:
        raise ValueError(f'{name}: unexpected owners {sorted(set(counts) - allowed)}; '
                         f'missing {sorted(allowed - set(counts))}')
    check_map_archive(name, inputs)
    libs = {flag.lower() for flag in flags}
    required = expected_libraries(name)
    if libs != required:
        raise ValueError(f'{name}: unexpected libraries {sorted(libs - required)}; '
                         f'missing {sorted(required - libs)}')
    return Link(inputs, flags, dict(sorted(counts.items())))


def checked_edges(graph, *, profile='release'):
    targets = {f'bin/{package(n)}/{n}.exe': n for n in NAMES}
    return codec_links({name: validate_link(name, inputs, flags, expected(name))
                        for name, (inputs, flags) in link_edges(graph, targets, profile=profile).items()})


def check_graph(graph):
    edges = checked_edges(graph)
    return ({name: edge.owners for name, edge in edges.items()},
            {name: sorted({lib.lower() for lib in edge.libraries}) for name, edge in edges.items()})


def check_imports(rows, *, names=None):
    for name in (NAMES if names is None else names):
        imports = {dll.lower() for dll in rows[name]['pe']['direct_imports']}
        check_transport(name, imports)
        banned = {'pdfium.dll', 'slang.dll', 'slang-compiler.dll'}  # Even the reader loads PDFium at runtime.
        if name not in PLAYERS:
            banned |= {'mf.dll', 'mfplat.dll', 'mfreadwrite.dll'} | {s for s in imports if s.startswith('xaudio2_')}
        if banned & imports:
            raise ValueError(f'{name}: disallowed direct imports {sorted(banned & imports)}')
