"""Compile the isolated Windows crash probe without linking or launching an executable."""
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import subprocess

from .build import parse_build
from .studio_msvc_codeview import check_objects
from .studio_msvc_crash_graph import ARCHIVE, SOURCES, inspect
from .studio_msvc_evidence import tool_ids
from .studio_msvc_files import digest, read, write
from .studio_msvc_source import LINES

WORKSPACE = f"""[workspace]
members = ["probe"]
[workspace.package]
mcpp = ">=2026.11.21.1"
standard = "c++23"
[workspace.toolchain]
windows = "msvc@system"
[workspace.build]
cxx_runtime = "self-contained"
[workspace.target.'cfg(os = "windows")'.build]
cxxflags = ["/Zc:__cplusplus"]
[workspace.profile.{LINES}]
opt = 2
debug = false
ndebug = true
trim_paths = true
dialect_cxxflags = ["/Z7"]
"""


def _stage(root, source, include):
    package = ('[package]\nnamespace="trial"\nname="probe"\nversion="0.1.0"\n'
               '[targets.probe_objects]\nkind="lib"\n[build]\n'
               f'sources={json.dumps(SOURCES)}\ninclude_dirs={json.dumps([include.as_posix()])}\n')
    files = {'mcpp.toml': WORKSPACE.encode(), 'probe/mcpp.toml': package.encode()}
    for script in ('scripts/dev/build.ps1', 'scripts/dev/mcpp-env.ps1'):
        files[script] = read(source / script)
    for name in (*SOURCES, 'studio_crash_unwind.hpp'):
        files['probe/' + name] = read(Path(__file__).resolve().with_name(name))
    root.mkdir()
    for name, raw in files.items():
        write(root / name, raw)
    return {name: sha256(raw).hexdigest() for name, raw in files.items()}


def build(root: Path, source: Path, compile_tool: Path):
    """Use the paired MSVC link.exe path to identify its cl.exe sibling."""
    include = source / 'include'
    if (not root.is_absolute() or root.parent.resolve(strict=True) != root.parent
            or root.is_relative_to(source) or include.resolve(strict=True) != include or not include.is_dir()
            or not compile_tool.is_absolute() or compile_tool.name.lower() != 'link.exe'
            or any(os.getenv(key) for key in ('CL', '_CL_', 'LINK', '_LINK_'))):
        raise ValueError('Expected an isolated probe build and no tool overrides')
    tools = tool_ids(compile_tool)
    files = _stage(root, source, include)
    db = root / 'commands.json'
    args = ['pwsh', '-NoProfile', '-File', 'scripts/dev/build.ps1', '--profile', LINES,
            '--cache', 'local', '-j', '1', '--message-format', 'json', '-p', 'probe']
    env = dict(os.environ, MCPP_JOBS='1', MCPP_OFFLINE='1', MCPP_BUILD_CACHE='local', MCPP_COMPILE_COMMANDS=str(db))
    with (root / 'build.log').open('xb') as log:
        result = subprocess.run(args, cwd=root, env=env, stdout=subprocess.PIPE, stderr=log, timeout=600, check=True)
    version, data = parse_build(result.stdout)
    config = data['configuration']
    target = Path(config['outputDir'])
    item, = data['artifacts']
    if (data['status'] != 'ok' or config['profile'] != LINES or config['triple'] != 'x86_64-pc-windows-msvc'
            or not re.fullmatch('[0-9a-f]{16}', target.name) or target.parent != root / 'target/x86_64-windows-msvc'
            or target.resolve(strict=True) != target or item['kind'] != 'static' or item['name'] != 'probe_objects'
            or Path(item['path']) != target / ARCHIVE or not read(target / ARCHIVE).startswith(b'!<arch>\n')):
        raise ValueError('Expected a single x64 static probe archive')
    commands, graph, history = read(db), read(target / 'build.ninja'), read(target / '.ninja_log')
    records = inspect(root, include, compile_tool, target, json.loads(commands), graph.decode('utf8'), history)
    codeview = check_objects(target, records)
    if codeview['objects_with_lines'] != len(SOURCES):
        raise ValueError('Missing probe CodeView line information')
    if tools != tool_ids(compile_tool) or any(digest(root / name) != expected for name, expected in files.items()):
        raise ValueError('Changed probe toolchain or sources')
    summary = dict(mcpp=version, profile=LINES, triple=config['triple'], directory=target.name, files=files,
                   jobs=1, cache='local', tools_sha256=tools, commands_sha256=sha256(commands).hexdigest(),
                   graph_sha256=sha256(graph).hexdigest(), ninja_log_sha256=sha256(history).hexdigest(),
                   archive_sha256=digest(target / ARCHIVE), codeview=codeview, objects=records)
    return tuple(target / name for name in records), summary
