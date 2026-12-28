"""A new, source-only Linux workspace per run. Never change a checkout's mcpp profiles."""
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import subprocess
import tomllib

from .build import ROOT
from .studio_elf_profiles import profile_settings
from .studio_sources import TREES, selected as source_file

DRIVERS = ('ar', 'as', 'gcc', 'ld')
REQUIRED = {'mcpp.toml', 'scripts/dev/build.sh', 'scripts/dev/mcpp-env.sh', 'tools/linux-gcc/bin/g++',
            'tools/mcpp/cgpui_build.cppm', 'tools/mcpp/mcpp.toml', 'tools/mcpp/empty_library.cpp',
            'examples/studio/main.cpp', 'tests/studio/native.cpp',
            'third_party/plutovg/LICENSE', 'third_party/lunasvg/LICENSE', 'third_party/plutovg/source/FTL.TXT'}


def selected(name):
    return source_file(name, REQUIRED)


def manifest(original, source, profile='ship-linux'):
    """The pinned GCC driver needs workspace-wide C++ flags; the C dependency is an explicit root."""
    if not re.fullmatch(r'/[a-zA-Z0-9_./-]+', str(source)) or '..' in Path(source).parts:
        raise ValueError('Use a short absolute Linux destination without spaces or special characters')
    settings = tomllib.loads(original)['workspace']
    if (settings['build']['cxx_runtime'] != 'self-contained'
            or settings['toolchain']['linux']['tools']['cxx'] != '/usr/bin/g++'):
        raise ValueError('Expected the GCC Linux workspace and static libstdc++')
    remap = f'-ffile-prefix-map={source}=.'
    extra = f"""
[workspace.target.'cfg(os = "linux")'.build]
cxxflags = ["{remap}"]
""" + profile_settings(profile, remap)
    tomllib.loads(original + extra)
    return (original + extra).encode('utf8')


def digest(data):
    return sha256(data).hexdigest()


def write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open('xb') as out:
        out.write(data)


def validate_destination(folder):
    if (not folder.is_absolute() or os.path.lexists(folder) or folder.parent.resolve(strict=True) != folder.parent
            or any((p / 'build.ninja').is_file() for p in folder.parents)
            or (folder.is_relative_to(ROOT) and not folder.is_relative_to(ROOT / 'build'))):
        raise ValueError('Use a fresh destination outside the checkout or under build/')


def prepare(folder, profile='ship-linux'):
    validate_destination(folder)
    source = folder / 'source'
    query = ['git', 'ls-files', '-z', '--cached', '--others', '--exclude-standard', '--',
             *TREES, 'scripts/dev', 'tools/mcpp', 'tools/linux-gcc', 'mcpp.toml']
    files = {name for name in subprocess.check_output(query, cwd=ROOT).decode('utf8').split('\0')
             if name and selected(name)}
    if not REQUIRED <= files:
        raise ValueError(f'Missing workspace files: {sorted(REQUIRED - files)}')
    config = ROOT / 'mcpp.toml'
    if config.resolve(strict=True) != config or not config.is_file():
        raise ValueError('Expected an ordinary workspace manifest')
    original = config.read_text('utf8')
    generated = manifest(original, source, profile)
    folder.mkdir()
    hashes = {}
    for name in sorted(files - {'mcpp.toml'}):
        src, dest = ROOT / name, source / name
        if not src.is_file() or src.resolve(strict=True) != src:
            raise ValueError(f'Expected an ordinary source: {name}')
        data = src.read_bytes().replace(b'\r\n', b'\n')
        write(dest, data)
        hashes[name] = digest(data)
        if name.endswith(('.sh', '/g++')):
            dest.chmod(0o755)
    for name in DRIVERS:
        src = ROOT / 'tools/linux-gcc/bin' / name
        actual = os.readlink(src) if src.is_symlink() else src.read_text().strip()
        if actual != f'/usr/bin/{name}':
            raise ValueError(f'Unexpected host driver: {name}')
        (source / 'tools/linux-gcc/bin' / name).symlink_to(actual)
    hashes['mcpp.toml'] = digest(original.encode('utf8'))
    identity = digest(json.dumps(hashes, sort_keys=True).encode('utf8'))
    write(folder / 'inputs.json', json.dumps(dict(identity=identity, files=hashes, generated=digest(generated)),
                                               indent=2).encode('utf8'))
    write(source / 'mcpp.toml', generated)
    return identity


def check(folder):
    data = json.loads((folder / 'inputs.json').read_bytes())
    files, source = data['files'], folder / 'source'
    if not REQUIRED <= files.keys() or digest(json.dumps(files, sort_keys=True).encode('utf8')) != data['identity']:
        raise ValueError('Source receipt mismatch')
    expected = set(files)
    for driver in DRIVERS:
        name = f'tools/linux-gcc/bin/{driver}'
        path = source / name
        if not path.is_symlink() or os.readlink(path) != f'/usr/bin/{driver}':
            raise ValueError('Changed host driver')
        expected.add(name)
    for root, dirs, names in os.walk(source):
        dirs[:] = [d for d in dirs if d not in ('target', '.mcpp')]
        if any((Path(root) / d).is_symlink() for d in dirs):
            raise ValueError('Unexpected linked source directory')
        if any((Path(root) / name).relative_to(source).as_posix() not in expected for name in names):
            raise ValueError('Unexpected extra workspace file')
    for name, wanted in (files | {'mcpp.toml': data['generated']}).items():
        path = source / name
        if not selected(name) or path.resolve(strict=True) != path or digest(path.read_bytes()) != wanted:
            raise ValueError(f'Changed trial source: {name}')
    return data['identity']
