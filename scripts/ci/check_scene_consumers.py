"""Check the five G1 consumers in one mcpp Release build. Never run build commands."""
import argparse
from pathlib import Path
import re
import sys

from check_scene_shader_payloads import check, payloads
from size_tools.studio_ninja import bindings


# Match the optional packages' source globs, not a fixed object count.
ROOT = Path(__file__).resolve().parents[2]
PACKAGES = {'scene-pass': 'src/renderer/scene', 'scene3d': 'src/scene3d', 'scene-gltf': 'src/scene_gltf',
            'image-filter': 'src/renderer/filter', 'mesh-pass': 'src/renderer/mesh',
            'compute': 'src/renderer/compute', 'render-graph': 'src/renderer/graph',
            'native-pass': 'src/renderer/native', 'native-dx12': 'src/renderer/native_dx12',
            'native-vulkan': 'src/renderer/native_vulkan', 'native-metal': 'src/renderer/native_metal',
            'external-vulkan': 'src/renderer/external_vulkan',
            'external-dx12': 'src/renderer/external_dx12', 'external-metal': 'src/renderer/external_metal'}
CONSUMERS = {
    'component-lab/lab_empty': (),
    'component-lab/lab_button': (),
    'example-ledger-workbench/lab_ledger_workbench': (),
    'example-scene3d/lab_scene3d': ('scene-pass', 'scene3d'),
    'example-scene-gltf/lab_scene_model': ('scene-pass', 'scene3d', 'scene-gltf'),
}


def objects(name, inputs, suffix, consumers=CONSUMERS):
    if not inputs or len(inputs) != len(set(inputs)):
        raise ValueError(f'{name}: empty or duplicate link inputs')
    expected = {}
    for package in consumers[name]:
        folder = ROOT / PACKAGES[package]
        expected[package] = {p.stem for p in folder.glob('*.cpp')}
        if not expected[package]:
            raise ValueError(f'{folder}: no scene sources')
    if not inputs[0].startswith(f'obj/cgpui_{name.split("/")[0]}/'):
        raise ValueError(f'{name}: wrong entry package')
    counts = dict.fromkeys(PACKAGES, 0)
    for path in inputs:
        match = re.fullmatch(r'obj/([\w-]+)/[0-9a-f]+/([\w./+-]+)' + re.escape(suffix), path)
        if not match or '..' in path.split('/'):
            raise ValueError(f'{name}: unsupported object path {path}')
        owner, source = match.groups()
        package = owner.removeprefix('cgpui_')
        if not name.startswith('tests-') and (package.startswith('tests-') or source.startswith('__ws/tests/')):
            raise ValueError(f'{name}: test object in consumer: {path}')
        for kind, folder in PACKAGES.items():
            prefix = f'__ws/{folder}/'
            if package != kind and not source.startswith(prefix):
                continue
            stem = source.removeprefix(prefix)
            if (owner != 'cgpui_' + kind or not source.startswith(prefix)
                    or stem not in expected.get(kind, ())):
                raise ValueError(f'{name}: unexpected scene input: {path}')
            expected[kind].remove(stem)
            counts[kind] += 1
    if any(expected.values()):
        raise ValueError(f'{name}: missing scene inputs: {expected}')
    return counts


def inventory(graph, platform, consumers=CONSUMERS):
    windows = platform == 'windows'
    tail = ('$ld /nologo /OUT:$out @$out.rsp $ldflags $unit_ldflags' if windows else
            '$cxx @$out.rsp -o $out $ldflags $unit_ldflags -Wl,--dependency-file=$out.d').split()
    targets = {'bin/' + name + ('.exe' if windows else ''): name for name in consumers}
    lines = graph.splitlines()
    found = {}
    rule_seen = False
    for i, line in enumerate(lines):
        if line.startswith(('include ', 'subninja ')):
            raise ValueError('Expected a self-contained mcpp graph')
        if line == 'rule cxx_link':
            rule = bindings(lines, i + 1)
            if (rule_seen or rule.get('command', '').split()[-len(tail):] != tail
                    or rule.get('rspfile') != '$out.rsp'
                    or rule.get('rspfile_content', '').lstrip('\ufeff') != '$in_newline'):
                raise ValueError('Unsupported cxx_link rule')
            rule_seen = True
        if not line.startswith('build bin/'):
            continue
        words = line.split()
        path = words[1].rstrip(':')
        if path not in targets:
            continue
        if not rule_seen or path in found or words[2:4] != [':', 'cxx_link']:
            raise ValueError(f'Duplicate or unsupported edge: {path}')
        # Order-only runtime files after || are not part of the response file.
        inputs = words[4:words.index('||') if '||' in words else None]
        found[path] = objects(targets[path], inputs, '.obj' if windows else '.o', consumers)
    if found.keys() != targets.keys():
        raise ValueError(f'Missing consumers: {sorted(targets.keys() - found.keys())}')
    return found


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--platform', required=True, choices=('windows', 'linux'))
    parser.add_argument('directory', type=Path, help='mcpp build directory containing build.ninja and bin/')
    args = parser.parse_args(argv)
    try:
        graph = (args.directory / 'build.ninja').read_text(encoding='utf-8')
        edges = inventory(graph, args.platform)
        shaders = payloads()
        passed = True
        for relative, counts in edges.items():
            path = args.directory / relative
            print(f'{relative} bytes={path.stat().st_size}', *(f'{k}={v}' for k, v in counts.items()))
            passed &= check(path, args.platform, bool(counts['scene-pass']), shaders)
        return 0 if passed else 1
    except (OSError, ValueError, OverflowError) as error:
        print(f'Cannot verify scene consumers: {error}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
