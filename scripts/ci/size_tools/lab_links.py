"""Bind the five staged baseline programs to their mcpp MSVC Release link inputs."""
from hashlib import sha256
import os
from pathlib import Path
import re

from . import studio_maps, studio_msvc_commands, studio_msvc_objects
from .consumers import CONSUMERS, PROBE
from .image_codec_links import codec_links
from .lab_policy import ENTRIES, PACKAGES, check_imports, expected_owners
from .studio_links import validate_link
from .studio_ninja import check_toolchain, link_edges
from .studio_pe import require_no_certificate


def release_edges(graph, linker):
    check_toolchain(graph, linker)
    # Match the two common profiles, not just one C++ entry in commands.json.
    pending = {'cflags', 'cxxflags'}
    for line in graph.splitlines():
        binding = re.fullmatch(r'\s*((?:unit_)?c(?:xx)?flags)\s*=\s*(.*)', line)
        if not binding:
            continue
        key, value = binding.groups()
        flags = re.sub(r'/ifcSearchDir "[^"]+"', '', value).split()
        if key.startswith('unit_'):
            if any(flag != '/Zc:__cplusplus' and not flag.startswith('-D') for flag in flags):
                raise ValueError('Unexpected mcpp per-unit Release override')
            continue
        allowed = {'/nologo', '/utf-8', '/EHsc', '/std:c++latest'}
        profile = [flag for flag in flags if flag not in allowed]
        if key not in pending or line[0].isspace() or sorted(profile) != ['/DNDEBUG', '/MT', '/O2']:
            raise ValueError(f'Expected the common MSVC Release profile for {key}')
        pending.remove(key)
    if pending:
        raise ValueError('Missing MSVC Release flags')
    targets = {f'bin/{PACKAGES[name]}/{name}.exe': name for name in CONSUMERS}
    result = {}
    for name, (inputs, flags) in link_edges(graph, targets).items():
        result[name] = validate_link(name, inputs, flags, expected_owners(name))
        # The three lab programs share a package. An owner count alone cannot
        # tell a swapped entry point or the effect demo from the chosen scene.
        own = [obj.split('/', 3)[-1] for obj in inputs
               if obj.startswith(f'obj/cgpui_{PACKAGES[name]}/')]
        entry = Path(ENTRIES[name]).with_suffix('.obj').name
        if (own.count(entry) != 1 or
                set(own) & {'button.obj', 'main.obj', 'empty.obj', 'effect.obj', 'probe.obj'} != {entry}):
            raise ValueError(f'Unexpected scene entry for {name}')
    return codec_links(result)


def verify_files(files, rows):
    if files.keys() != {*CONSUMERS, PROBE} or rows.keys() != set(CONSUMERS):
        raise ValueError('Expected five staged programs and one build-only probe')
    root = files['lab_empty'].parent.parent
    if root.name != 'bin' or not root.is_absolute():
        raise ValueError('Expected an absolute mcpp bin directory')
    for name, path in files.items():
        package = 'component-lab' if name == PROBE else PACKAGES[name]
        if (path != root / package / (name + '.exe') or path.resolve() != path
                or not path.is_file() or not path.stat().st_size):
            raise ValueError(f'Unexpected mcpp artifact: {name}')
        if name != PROBE:
            data = path.read_bytes()
            if len(data) != rows[name]['exe_bytes'] or sha256(data).hexdigest() != rows[name]['exe_sha256']:
                raise ValueError(f'Staged and Release executables differ: {name}')
            require_no_certificate(data)
    check_imports(rows)
    return root


def inspect(files, rows, compiler, destination=None):
    if any(os.environ.get(key) for key in ('CL', '_CL_', 'LINK', '_LINK_')):
        raise ValueError('Remove MSVC environment overrides before inspecting Release inputs')
    compiler = Path(compiler)
    if not compiler.is_absolute() or compiler.name.lower() != 'cl.exe':
        raise ValueError('Expected an absolute MSVC compiler path')
    linker = compiler.with_name('link.exe')
    root = verify_files(files, rows)
    path_to_graph = root.parent / 'build.ninja'
    graph = path_to_graph.read_bytes()
    edges = release_edges(graph.decode('utf-8'), linker)
    for obj in studio_msvc_commands.selected(edges):
        path = root.parent / obj
        if not path.is_file() or path.resolve() != path or studio_msvc_objects.object_kind(path.read_bytes()) != 'coff':
            raise ValueError(f'Expected an x64 Release COFF object: {obj}')
    if path_to_graph.read_bytes() != graph:
        raise ValueError('mcpp graph changed during Release object inspection')
    digest = sha256(graph).hexdigest()
    maps = {}
    if destination is not None:
        if studio_maps.preflight(destination) != linker:
            raise ValueError('Map linker differs from the compiler toolset')
        inventory = dict(build=dict(graph_sha256=digest), consumers=rows)
        maps = studio_maps.collect_edges(root, inventory, destination, linker, edges, PACKAGES.__getitem__)
    return dict(graph_sha256=digest, owners={name: edge.owners for name, edge in edges.items()},
                libraries={name: sorted({lib.lower() for lib in edge.libraries}) for name, edge in edges.items()},
                maps=maps)
