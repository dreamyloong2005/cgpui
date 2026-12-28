"""An isolated lab_preview entry build. Never run Ninja commands or edit the checkout."""
from contextlib import contextmanager
import json
import os
from pathlib import Path
import re
import shutil
import sys
from tempfile import TemporaryDirectory

from size_tools.image_codec_links import codec_owners
from size_tools.studio_links import COMMON, expected_libraries
from size_tools.studio_ninja import bindings, link_edges
from size_tools.svg_elf_graph import OWNERS, link_flags

ROOT = Path(__file__).resolve().parents[2]
TARGETS = {'win32': 'x86_64-windows-msvc', 'linux': 'x86_64-linux-gnu'}
GC = '-Wl,--gc-sections'


def _linux_links(graph, directory, targets):
    lines, edges = graph.splitlines(), {}
    tail = '$cxx @$out.rsp -o $out $ldflags $unit_ldflags -Wl,--dependency-file=$out.d'.split()
    valid = False
    for i, line in enumerate(lines):
        if line.startswith(('include ', 'subninja ')):
            raise ValueError('Expected a self-contained mcpp graph')
        if line == 'rule cxx_link':
            rule = bindings(lines, i + 1)
            if (valid or rule.get('command', '').split()[-len(tail):] != tail
                    or rule.get('rspfile') != '$out.rsp' or rule.get('rspfile_content') != '$in_newline'):
                raise ValueError('Unsupported GCC link rule')
            valid = True
        if not line.startswith('build bin/'):
            continue
        words = line.split()
        name = targets.get(words[1].rstrip(':'))
        if not name:
            continue
        if not valid or name in edges or words[2:4] != [':', 'cxx_link']:
            raise ValueError('Invalid or duplicate inspector link')
        local = bindings(lines, i + 1)
        # mcpp supplies the sysroot, specs and runtime again in the scratch build.
        # Keep only the inspector package's section GC and validated library list.
        flags = local.get('ldflags', '').split()
        if flags.count(GC) != 1:
            raise ValueError('Expected section GC for inspector')
        flags.remove(GC)
        local['ldflags'] = ' '.join(flags)
        sdk = os.getenv('VULKAN_SDK')
        if sdk and not re.fullmatch(r'/[\w./-]+', sdk):
            raise ValueError('Unexpected Vulkan SDK directory')
        checked = link_flags(local, directory, sdk, 'release', name)
        libraries = [f for f in checked if f.startswith('-l') or f == f'-L{sdk}/lib']
        edges[name] = words[4:words.index('||') if '||' in words else None], [GC, *libraries]
    if edges.keys() != set(targets.values()):
        raise ValueError('Missing inspector link')
    return edges


def _ordinary(path):
    if not path.is_file() or not path.stat().st_size or path.resolve(strict=True) != path:
        raise ValueError(f'Expected an ordinary nonempty input: {path.name}')
    return path


def _inputs(directory, windows):
    graph = _ordinary(directory / 'build.ninja').read_text('utf-8')
    targets = {'bin/inspector/lab_' + name + ('.exe' if windows else ''): name
               for name in ('preview', 'inspector')}
    edges = link_edges(graph, targets) if windows else _linux_links(graph, directory, targets)
    objects, flags = edges['preview']
    other, other_flags = edges['inspector']
    if windows and {f.lower() for f in flags} != expected_libraries('lab_preview'):
        raise ValueError('Unexpected MSVC preview libraries')
    suffix = 'obj' if windows else 'o'
    # Both binaries have exactly the same support code. Do not strip other
    # packages' preview.o (in particular cgpui_devtools), only the two mains.
    if (not objects or not re.fullmatch(r'obj/cgpui_inspector/[a-f0-9]{8}/preview\.' + suffix, objects[0])
            or other != [objects[0].replace('/preview.', '/main.'), *objects[1:]] or flags != other_flags):
        raise ValueError('Expected identical dependencies apart from the inspector entry points')
    owners = COMMON if windows else OWNERS - {'cgpui_tests-svg-windows'}
    owners = owners | {'cgpui_component-lab', 'cgpui_devtools', 'cgpui_inspector'}
    owners |= codec_owners('lab_preview', objects[1:], suffix)
    seen, paths = set(), []
    for obj in objects[1:]:
        match = re.fullmatch(r'obj/([\w-]+)/[a-f0-9]{8}/(?:[\w-]+/)*([\w-]+)\.' + suffix, obj, re.ASCII)
        if (not match or match[1] not in owners or match[2].lower() == 'main'
                or (match[1] == 'cgpui_inspector' and match[2].lower() == 'preview')):
            raise ValueError('Unexpected inspector object')
        seen.add(match[1])
        paths.append(_ordinary(directory / obj))
    if seen != owners or len(set(paths)) != len(paths):
        raise ValueError('Incomplete or duplicate preview inputs')
    return paths, flags


def _prepare(work, windows, objects, flags):
    app = work / 'examples/inspector'
    app.mkdir(parents=True)
    (work / 'scripts/dev').mkdir(parents=True)
    for file in ('build', 'mcpp-env'):
        script = 'scripts/dev/' + file + ('.ps1' if windows else '.sh')
        shutil.copyfile(_ordinary(ROOT / script), work / script)
    shutil.copyfile(_ordinary(ROOT / 'examples/inspector/preview.cpp'), app / 'preview.cpp')
    toolchain = json.dumps((ROOT / 'tools/linux-gcc').as_posix())
    (work / 'mcpp.toml').write_text(f"""[workspace]
members = ["examples/inspector"]
[workspace.package]
mcpp = ">=2026.11.21.1"
standard = "c++23"
[workspace.toolchain]
windows = "msvc@system"
linux = {{ path = {toolchain}, family = "gcc", sysroot = "/", tools = {{ cxx = "/usr/bin/g++" }} }}
[workspace.build]
cxx_runtime = "self-contained"
[workspace.target.'cfg(os = "windows")'.build]
cxxflags = ["/Zc:__cplusplus"]
""", encoding='utf-8')
    rsp = work / 'deps.rsp'
    rsp.write_text(''.join(f'"{path.as_posix()}"\n' for path in objects), encoding='utf-8')
    includes = [(ROOT / path).as_posix() for path in ('include', 'examples/inspector')]
    (app / 'mcpp.toml').write_text(f"""[package]
namespace = "trial"
name = "inspector"
version = "0.1.0"
[build]
include_dirs = {json.dumps(includes)}
ldflags = {json.dumps(['@' + rsp.as_posix(), *flags])}
[targets.lab_preview]
kind = "bin"
main = "preview.cpp"
""", encoding='utf-8')


@contextmanager
def source_workspace(output_dir):
    """Use only the outputDir of the caller's verified native inspector Release build."""
    directory = Path(output_dir)
    if (sys.platform not in TARGETS or directory.parent != ROOT / 'target' / TARGETS[sys.platform]
            or not re.fullmatch('[0-9a-f]{16}', directory.name)
            or not re.fullmatch(r'(?:[A-Za-z]:)?/[\w./ -]+', ROOT.as_posix())):
        raise ValueError('Expected the local native mcpp output directory')
    windows = sys.platform == 'win32'
    objects, flags = _inputs(directory, windows)
    parent = ROOT / 'build/devtools'
    if parent.resolve() != parent:
        raise ValueError('Redirected preview workspace')
    parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=parent, prefix='preview-source-') as tmp:
        work = Path(tmp)
        _prepare(work, windows, objects, flags)
        yield work, len(objects)
