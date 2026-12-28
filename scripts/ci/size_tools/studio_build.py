"""Build and bind the Studio inventory to one Windows Release invocation."""
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from .build import ROOT, compiler_settings, parse_build
from .consumers import select_artifacts
from .studio_links import NAMES, check_graph, package


def inspect_build(version, data, target):
    selected = select_artifacts(data, target, NAMES)
    config = data['configuration']
    if config['triple'] != 'x86_64-pc-windows-msvc':
        raise ValueError('Expected a Windows x64 MSVC build')
    directory = Path(config['outputDir']).resolve()
    root = directory / 'bin'
    for name, path in selected.items():
        if path != root / package(name) / (name + '.exe'):
            raise ValueError(f'Unexpected mcpp output path: {path}')
    graph = (directory / 'build.ninja').read_bytes()
    counts, libraries = check_graph(graph.decode('utf-8'))
    return root, dict(mcpp=version, profile=config['profile'], triple=config['triple'],
                      fingerprint=config['fingerprint'], graph_sha256=sha256(graph).hexdigest(),
                      link_objects_by_owner=counts, link_libraries=libraries)


def release(members, *, jobs=2):
    if any(os.environ.get(var) for var in ('CL', '_CL_', 'LINK', '_LINK_')):
        raise ValueError('Remove MSVC compiler and linker environment overrides before checking isolation')
    if os.name != 'nt':
        raise ValueError('Studio PE build requires Windows')
    command = ['pwsh', '-NoProfile', '-File', 'scripts/dev/build.ps1',
               '--release', '-j', str(jobs), '--message-format', 'json']
    for member in members:
        command.extend(['-p', member])
    with TemporaryDirectory() as folder:
        database = Path(folder) / 'commands.json'
        result = subprocess.run(command, cwd=ROOT, check=True, timeout=1200,
                                stdout=subprocess.PIPE,
                                env=dict(os.environ, MCPP_COMPILE_COMMANDS=str(database)))
        # Build events may include private launch environment. Never persist them.
        version, data = parse_build(result.stdout)
        return version, data, json.loads(database.read_bytes())


def build():
    members = ['examples/component_lab', *('examples/' + n[4:] for n in NAMES[1:])]
    version, data, database = release(members)
    root, metadata = inspect_build(version, data, ROOT / 'target')
    compiler, flags = compiler_settings(database, ROOT / 'examples/component_lab/empty.cpp')
    metadata.update(compiler=compiler.name, empty_compile_flags=flags, members=members)
    return root, metadata
