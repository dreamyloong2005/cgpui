"""Stage one Windows source snapshot for the whole compiler comparison."""
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import tomllib

from .build import ROOT
from .studio_msvc_files import read, write
from .studio_msvc_scratch import scratch_destination
from .studio_sources import TREES, selected
from .svg_targets import targets

PROFILES = ('release', 'ship-size', 'ship-gw', 'ship-lto')
# Independent symbol build; never a fifth candidate in the size/runtime matrix.
LINES = 'ship-lines'
BUILD_PROFILES = (*PROFILES, LINES)
MEMBERS = ('third_party/plutovg', *targets(True)[0])
REQUIRED = {'mcpp.toml', 'scripts/dev/build.ps1', 'scripts/dev/mcpp-env.ps1',
            'tools/mcpp/cgpui_build.cppm', 'tools/mcpp/mcpp.toml', 'tools/mcpp/empty_library.cpp',
            'third_party/lunasvg/LICENSE', 'third_party/plutovg/LICENSE', 'third_party/plutovg/source/FTL.TXT',
            'third_party/stb/stb_image.h', 'examples/studio/main.cpp', 'tests/studio/native.cpp',
            *(member + '/mcpp.toml' for member in MEMBERS)}


def manifest(original):
    cfg = tomllib.loads(original.decode('utf-8'))['workspace']
    if (cfg['build']['cxx_runtime'] != 'self-contained' or cfg['toolchain']['windows'] != 'msvc@system'
            or not set(MEMBERS) <= set(cfg['members']) or set(PROFILES) & cfg.get('profile', {}).keys()):
        raise ValueError('Expected the ordinary MSVC Release workspace')
    # dialect_cxxflags reaches dependencies, unlike a root-only cxxflags.
    # The C library is an explicit root in every profile, even in Release.
    result = original
    for name in PROFILES[1:]:
        flags = ('dialect_cxxflags = ["/Gw"]\ncflags = ["/Gw"]\n' if name == 'ship-gw' else
                 'lto = true\n' if name == 'ship-lto' else '')
        result += (f'\n[workspace.profile.{name}]\nopt = {1 if name == "ship-size" else 2}\n'
                   'debug = false\nndebug = true\ntrim_paths = true\n' + flags).encode()
    tomllib.loads(result.decode('utf-8'))
    return result


def destination(output, scratch_build=None):
    if scratch_build is None:
        return output.parent.resolve(strict=True) / output.name
    return scratch_destination(ROOT, scratch_build, output)


def prepare(folder, *, scratch_build=None):
    allowed = (folder.is_relative_to(ROOT / 'build') if scratch_build is None else
               folder == destination(Path(folder.name), scratch_build))
    if (not folder.is_absolute() or os.path.lexists(folder)
            or folder.parent.resolve(strict=True) != folder.parent or not allowed):
        raise ValueError('Use a new directory under build/ with an existing parent')
    raw = subprocess.check_output(['git', 'ls-files', '-z', '--cached', '--others', '--exclude-standard',
                                   '--', *TREES, 'scripts/dev', 'tools/mcpp', 'mcpp.toml'], cwd=ROOT)
    files = {name for name in raw.decode('utf-8').split('\0') if selected(name, REQUIRED)}
    if not REQUIRED <= files:
        raise ValueError(f'Missing Windows workspace files: {sorted(REQUIRED - files)}')
    original = read(ROOT / 'mcpp.toml')
    generated = manifest(original)
    folder.mkdir()
    source = folder / 'source'
    hashes = {}
    for name in sorted(files - {'mcpp.toml'}):
        data = read(ROOT / name)
        write(source / name, data)
        hashes[name] = sha256(data).hexdigest()
    hashes['mcpp.toml'] = sha256(generated).hexdigest()
    receipt = dict(files=hashes, original_manifest_sha256=sha256(original).hexdigest())
    payload = json.dumps(receipt, indent=2, sort_keys=True).encode()
    write(folder / 'inputs.json', payload)
    write(source / 'mcpp.toml', generated)
    return sha256(payload).hexdigest()


def check(folder, identity):
    payload = read(folder / 'inputs.json')
    if sha256(payload).hexdigest() != identity:
        raise ValueError('Changed source inventory')
    source, files = folder / 'source', json.loads(payload)['files']
    seen = set()
    for base, dirs, names in os.walk(source):
        for directory in dirs:
            path = Path(base) / directory
            if path.resolve(strict=True) != path:
                raise ValueError('Unexpected linked workspace directory')
        if Path(base) == source:
            dirs[:] = [d for d in dirs if d not in ('target', '.mcpp')]
        for leaf in names:
            path = Path(base) / leaf
            name = path.relative_to(source).as_posix()
            # mcpp's host build-script cache is local to each member.
            if (name.endswith('/target/.build-mcpp/' + leaf)
                    and name.removesuffix('/target/.build-mcpp/' + leaf) + '/build.mcpp' in files
                    and leaf in ('build.mcpp.cache', 'build.mcpp.ctx', 'build.mcpp.exe', 'graph.json')
                    and path.resolve(strict=True) == path):
                continue
            if name not in files or sha256(read(path)).hexdigest() != files[name]:
                raise ValueError(f'Changed or unexpected trial source: {name}')
            seen.add(name)
    if seen != files.keys() or not REQUIRED <= seen:
        raise ValueError('Missing trial sources')
