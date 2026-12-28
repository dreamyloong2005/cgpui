"""B2: stage one Windows x64 MSVC source copy, without invoking the compiler.

    python -B scripts/dev/size_tools/workspace.py D:\\tmp\\b2 --dry-run
    python -B scripts/dev/size_tools/workspace.py D:\\tmp\\b2

Use a new, short path with an existing parent. Run the printed commands from
that same copy with mcpp 2026.12.13.2. Keep each run's compile_commands.json,
build.ninja, map and EXE before the next build. No changes to ordinary release.
"""
import argparse
import os
from pathlib import Path
import platform
import re
import subprocess
import sys
import tomllib

if __package__:
    from . import image_codec
else:
    import image_codec

ROOT = Path(__file__).resolve().parents[3]
PROFILES = ('ship-base', 'ship-size', 'ship-gw', 'ship-lto')
MODELS = {
    'buckets': ('charts/buckets_test.cpp', 'charts/series.cpp', 'charts/series_geometry.cpp'),
    'incremental': ('markdown/incremental_test.cpp', 'markdown/document.cpp',
                    'markdown/document_blocks.cpp', 'markdown/document_lines.cpp',
                    'markdown/table.cpp', 'core/utf8.cpp'),
}
MODULES = 'app core ui platform renderer dock data_grid dates viewport charts markdown raster'.split()
BACKENDS = 'platform-win32 renderer-win32-composition renderer-vulkan renderer-dx12 renderer-windows'.split()
EXAMPLES = ('examples/component_lab', 'examples/ledger_workbench', 'examples/charts', 'examples/markdown')
SUITES = ('tests/ledger_workbench', 'tests/charts', 'tests/markdown')
MEMBERS = {
    *('packages/' + name for name in MODULES + BACKENDS),
    'third_party/plutovg', 'third_party/lunasvg', 'examples/data_grid', 'examples/dock',
    *EXAMPLES, *SUITES,
}

# Exact directories, not recursive trees: no local datasets, caches, SDKs,
# probes' output, VCS metadata or toolchain state from the original workspace.
SOURCE_DIRS = {
    *(path for path in MEMBERS if path.startswith(('examples/', 'tests/'))),
    'examples/component_lab/tests', 'third_party/stb',
    'third_party/lunasvg/include', 'third_party/lunasvg/source',
    'third_party/plutovg/include', 'third_party/plutovg/source',
    'include/cgpui', *('include/cgpui/' + name for name in MODULES),
    'include/cgpui/ui/detail', 'include/cgpui/ui/observation',
    'include/cgpui/renderer/planning', 'include/cgpui/renderer/text',
    *('src/' + name for name in MODULES),
    'src/platform/win32', 'src/ui/observation', 'src/ui/widgets', 'src/ui/workbench',
    'src/renderer/dx12', 'src/renderer/dx12/generated', 'src/renderer/planning',
    'src/renderer/text', 'src/renderer/vulkan', 'src/renderer/vulkan/generated',
    'src/renderer/windows', 'src/renderer/win32_composition',
}
REQUIRED = {
    *(path + '/mcpp.toml' for path in MEMBERS),
    *image_codec.SOURCES,
    'scripts/dev/build.ps1', 'scripts/dev/test.ps1', 'scripts/dev/test-renderer.ps1',
    'scripts/dev/mcpp-env.ps1', 'tools/mcpp/mcpp.toml', 'tools/mcpp/cgpui_build.cppm',
    'tools/mcpp/empty_library.cpp', 'third_party/lunasvg/LICENSE', 'third_party/plutovg/LICENSE',
    'third_party/plutovg/source/FTL.TXT', 'third_party/stb/stb_image.h',
}


def manifest(text, models=False, *, codec=False):
    workspace = tomllib.loads(text)['workspace']
    if (workspace['toolchain']['windows'] != 'msvc@system' or
            workspace['build']['cxx_runtime'] != 'self-contained'):
        raise ValueError('expected Windows msvc@system and static CRT')
    if not MEMBERS.issubset(workspace['members']):
        raise ValueError('missing B2 workspace member')
    if (image_codec.MEMBER in workspace['members']) != codec:
        raise ValueError('review B2 image-codec dependency before adding the member')
    selected_members = MEMBERS | ({image_codec.MEMBER} if codec else set())
    members = ''.join(f'    "{m}",\n' for m in workspace['members'] if m in selected_members)
    if models:
        members += ''.join(f'    "models/{m}",\n' for m in MODELS)
    text, count = re.subn(r'(?ms)^members = \[\n.*?^\]', 'members = [\n' + members + ']', text)
    if count != 1:
        raise ValueError('unexpected workspace member list')
    text = text.replace('mcpp = ">=2026.11.21.1"', 'mcpp = ">=2026.12.13.2"')
    for name in PROFILES:
        text += (f'\n[workspace.profile.{name}]\nopt = {1 if name == "ship-size" else 2}\n'
                 'debug = false\nndebug = true\ntrim_paths = true\nldflags = ["/MAP"]\n')
        if name == 'ship-gw':
            # cxxflags affects only selected roots. All C++ needs dialect_cxxflags;
            # all C is in plutovg, explicitly selected in EVERY build below.
            text += 'dialect_cxxflags = ["/Gw"]\ncflags = ["/Gw"]\n'
        if name == 'ship-lto':
            text += 'lto = true\n'
    if tomllib.loads(text)['workspace']['package']['mcpp'] != '>=2026.12.13.2':
        raise ValueError('review B2 mcpp version before using the new workspace')
    return text


def selected(name):
    directory, _, leaf = name.rpartition('/')
    if name in REQUIRED or (directory in MEMBERS and leaf == 'build.mcpp'):
        return True
    if directory not in SOURCE_DIRS or not re.fullmatch(r'[\w-]+\.(cpp|hpp|c|h|inc)', leaf):
        return False
    # Also omit conventional local credential headers, even if not gitignored.
    return not re.search(r'credential|secret|password|private[-_]key|api[-_]?key|auth[-_]token', leaf, re.I)


def sources(root, *, codec=False):
    # Include work in progress, but honour Git's excludes for untracked files.
    listing = subprocess.check_output(
        ['git', 'ls-files', '-z', '--cached', '--others', '--exclude-standard',
         '--', 'examples', 'include', 'packages', 'scripts/dev', 'src', 'tests',
         'third_party', 'tools/mcpp'], cwd=root)
    required = REQUIRED | ({image_codec.MANIFEST} if codec else set())
    files = {name for name in listing.decode('utf-8').split('\0') if name in required or selected(name)}
    if missing := required - files:
        raise ValueError(f'missing build inputs: {sorted(missing)}')
    return sorted(files)


def regular(path):
    if path.resolve(strict=True) != path or not path.is_file():
        raise ValueError(f'not an ordinary in-tree source: {path}')
    return path


def add_models(output):
    for name, (test, *units) in MODELS.items():
        directory = output / 'models' / name
        directory.mkdir(parents=True)
        paths = ', '.join(f'"../../src/{unit}"' for unit in units)
        with (directory / 'mcpp.toml').open('x', encoding='utf-8', newline='\n') as stream:
            stream.write(f'[package]\nnamespace = "cgpui"\nname = "b2-{name}"\nversion = "0.1.0"\n'
                         f'[build]\ninclude_dirs = ["../../include"]\nsources = [{paths}]\n'
                         f'[targets.b2_{name}]\nkind = "bin"\nmain = "../../tests/{test}"\n')


def prepare(root, output, dry_run=False, models=False):
    if os.path.lexists(output):
        raise FileExistsError(f'refusing to overwrite {output}')
    output = output.parent.resolve(strict=True) / output.name
    if output.is_relative_to(root) and not output.is_relative_to(root / 'build'):
        raise ValueError('choose a destination outside the repository or under build/')
    original = regular(root / 'mcpp.toml').read_text('utf-8')
    codec = image_codec.declared(original, lambda path: regular(root / path).read_text('utf-8'))
    text = manifest(original, models, codec=codec)
    if dry_run:
        print(text)
        return
    if sys.platform != 'win32' or platform.machine().lower() not in ('amd64', 'x86_64'):
        raise ValueError('requires Windows x64 MSVC')
    files = sources(root, codec=codec)
    if models:
        required = {('src/' if i else 'tests/') + unit
                    for group in MODELS.values() for i, unit in enumerate(group)}
        if missing := required.difference(files):
            raise ValueError(f'missing model inputs: {sorted(missing)}')
    output.mkdir()
    for name in files:
        dest = output / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        with dest.open('xb') as stream:
            stream.write(regular(root / name).read_bytes())
    if models:
        add_models(output)
    # Publish the workspace last so a failed copy cannot look buildable.
    with (output / 'mcpp.toml').open('x', encoding='utf-8', newline='\n') as stream:
        stream.write(text)
    print(f'Staged {len(files)} files. Run from {output} (mcpp 2026.12.13.2):')
    packages = ' '.join(f'-p {p}' for p in ('third_party/plutovg', *EXAMPLES))
    if models:
        packages = ' '.join(f'-p models/{name}' for name in MODELS)
    for profile in PROFILES:
        print(f'./scripts/dev/build.ps1 --profile {profile} --cache local {packages}')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('output', type=Path, help='new B2 workspace directory')
    parser.add_argument('--dry-run', action='store_true', help='print the manifest only; write nothing')
    parser.add_argument('--models', action='store_true', help='add standalone, UI-free model comparisons')
    args = parser.parse_args()
    try:
        prepare(ROOT, args.output, args.dry_run, args.models)
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        parser.error(str(exc))


if __name__ == '__main__':
    main()
