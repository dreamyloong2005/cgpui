"""Check fixed G1/S2 and external S3-S5 shader payloads without running the executables."""
import argparse
from pathlib import Path
import re
import sys

from metal_shader_payloads import metal_payloads, require_macos_executable
from offscreen_metal import METAL_COMPUTE, METAL_GRAPHICS
from offscreen_packages import checked_program

SUFFIXES = {'windows': ('_dxil', '_spirv'), 'linux': ('_spirv',), 'macos': ('_metal',)}


def payloads(pipeline='scene', *, include_metal=False, require_metal=False):
    if pipeline not in ('scene', 'filter'):
        raise ValueError('Unsupported shader pack')
    renderer = Path(__file__).resolve().parents[2] / 'src' / 'renderer'
    result = {}
    for file, suffix, width in (
        (f'dx12/generated/{pipeline}_dxil.inc', 'dxil', 1),
        (f'vulkan/generated/{pipeline}_spirv.inc', 'shader_spirv', 4),
    ):
        text = (renderer / file).read_text(encoding='utf-8')
        for stage in ('vertex', 'fragment'):
            name = f'{pipeline}_{stage}_{suffix}'
            pattern = rf'std::array<std::uint{width * 8}_t,\s*(\d+)>\s+{name}\s*\{{([^}}]+)\}};'
            matches = re.findall(pattern, text)
            if len(matches) != 1:
                raise ValueError(f'{file}: expected one {name} array')
            size, body = matches[0]
            values = body.strip().rstrip(',').split(',')
            if len(values) != int(size):
                raise ValueError(f'{file}: incomplete {name} array')
            result[name] = b''.join(int(v.strip().rstrip('U'), 16).to_bytes(width, 'little')
                                    for v in values)
    if include_metal or require_metal:
        result.update(metal_payloads(pipeline, required=require_metal))
    return result


def external_metal_payloads(package, magic):
    with package.open('rb') as stream:
        _, stages = checked_program(stream, package, magic)
    if tuple(stages) != (METAL_COMPUTE if magic == b'CGCP' else METAL_GRAPHICS):
        raise ValueError(f'{package}: expected a Metal {magic.decode()} program')
    # Match the source with or without the final 0..3 word-alignment spaces.
    return {name: stage[:-3] + stage[-3:].rstrip(b' ') for name, stage in stages.items()}


def check(path, platform, scene, shaders, pipeline='scene', *, data=None):
    if data is None:
        data = path.read_bytes()
    if platform == 'windows':
        offset = int.from_bytes(data[60:64], 'little')
        if not data.startswith(b'MZ') or offset < 64 or data[offset:offset + 4] != b'PE\0\0':
            raise ValueError(f'{path}: expected a PE executable')
    elif platform == 'macos':
        require_macos_executable(path, data)
    elif platform == 'linux':
        if not data.startswith(b'\x7fELF') or data[5:6] != b'\x01':
            raise ValueError(f'{path}: expected a little-endian ELF executable')
    else:
        raise ValueError(f'{path}: unsupported platform {platform}')

    errors = []
    if scene and not any(name.endswith(SUFFIXES[platform]) for name in shaders):
        raise ValueError(f'{path}: no {pipeline} reference stages for {platform}')
    for name, payload in shaders.items():
        expected = int(scene and name.endswith(SUFFIXES[platform]))
        found = data.count(payload)
        if found != expected:
            errors.append(f'{name}: expected {expected}, found {found}')
    print(f'{pipeline} expected={int(scene)} {path}: ' + ('; '.join(errors) or 'OK'))
    return not errors


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--platform', choices=SUFFIXES, required=True)
    parser.add_argument('--scene', type=Path, action='append', required=True)
    parser.add_argument('--filter', type=Path, action='append', default=[], help='S2-only consumer')
    parser.add_argument('--plain', type=Path, action='append', required=True)
    for option in ('--mesh-program', '--compute-program', '--graph-program'):
        parser.add_argument(option, type=Path, action='append', default=[],
                            help='external Metal package forbidden in all macOS controls (repeatable)')
    args = parser.parse_args(argv)
    try:
        packs = {kind: payloads(kind, include_metal=True, require_metal=args.platform == 'macos')
                 for kind in ('scene', 'filter')}
        for kind, magic, option, paths in (('S3', b'CGMP', 'mesh', args.mesh_program),
                                           ('S4', b'CGCP', 'compute', args.compute_program),
                                           ('S5', b'CGGM', 'graph', args.graph_program)):
            if paths and args.platform != 'macos':
                raise ValueError(f'--{option}-program requires --platform macos')
            for package in paths:
                packs[f'{kind} {package}'] = external_metal_payloads(package, magic)
        passed = True
        for owner, paths in (('scene', args.scene), ('plain', args.plain), ('filter', args.filter)):
            for path in paths:
                data = path.read_bytes()
                for pipeline, shaders in packs.items():
                    passed &= check(path, args.platform, owner == pipeline, shaders, pipeline, data=data)
        return 0 if passed else 1
    except (OSError, ValueError, OverflowError) as error:
        print(f'Cannot check scene shaders: {error}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
