"""Check seven or eight thin arm64 macOS consumers' shader payloads, not link inputs or GPU execution."""
import argparse
from pathlib import Path
import re
import sys

from check_offscreen_consumers import NATIVE_PROBE, WITH_GRAPH
from check_scene_shader_payloads import external_metal_payloads, payloads
from offscreen_shader_inventory import check_consumer

CONSUMERS = {**WITH_GRAPH, NATIVE_PROBE: ('native-pass',)}
METAL_EXTERNAL_PROBE = 'tests-external-metal/lab_metal_external_probe'
NATIVE = Path(__file__).resolve().parents[2] / 'tests/native_pass/probe_metal.mm'


def native_payloads():
    # Like the generated G1/S2 raw strings, the literal contains LF after
    # translation. Check both the whole library and each complete function.
    text = NATIVE.read_text(encoding='utf-8')
    sources = re.findall(r'constexpr auto source = R"\((.*?)\)";', text, re.S)
    if len(sources) != 1 or not sources[0].startswith('#include <metal_stdlib>\n') or '\0' in sources[0]:
        raise ValueError(f'{NATIVE}: expected one inline S6 library')
    source = sources[0]
    stages = re.findall(r'^(?:vertex float4 s6_vertex|fragment float4 s6_fragment)\(.*?^\}\n', source, re.M | re.S)
    if (len(stages) != 2 or not stages[0].startswith('vertex ') or not stages[1].startswith('fragment ')
            or not source.endswith(''.join(stages))):
        raise ValueError(f'{NATIVE}: incomplete S6 shader pair')
    return {'native_inline_metal': source.encode(), 'native_vertex_metal': stages[0].encode(),
            'native_fragment_metal': stages[1].encode()}


def programs(args):
    external = []
    kernels = set()
    for label, magic, paths, count in (('S3', b'CGMP', args.mesh, 2), ('S4', b'CGCP', args.compute, 3),
                                       ('S5', b'CGGM', args.graph, 2)):
        seen = set()
        for package in paths:
            shaders = external_metal_payloads(package, magic)
            seen.add(tuple(shaders.values()))
            if label == 'S4':
                # checked_program has already matched the kernel to the package group width.
                entry = shaders['msl_cs'].partition(b'[[kernel]]')[2].partition(b'(')[0]
                kernels.add(entry.split()[-1])
            external.append((label, str(package), shaders))
        if len(paths) != count or len(seen) != count:
            raise ValueError(f'Expected {count} distinct {label} Metal programs')
    if kernels != {b'compute_main_32', b'compute_main_64', b'compute_main_128'}:
        raise ValueError('Expected S4 group widths 32, 64 and 128')
    return external


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('bin', type=Path, help='one mcpp Release bin directory')
    parser.add_argument('mesh', type=Path, nargs=2, metavar='MESH', help='Metal tint and swap')
    parser.add_argument('--compute', type=Path, nargs=3, required=True, action='extend', help='count, weighted, bars')
    parser.add_argument('--graph', type=Path, nargs=2, required=True, action='extend', help='copy, swap')
    parser.add_argument('--external', action='store_true', help='also require the independent S6 Metal image probe')
    args = parser.parse_args(argv)
    try:
        fixed = {'scene-pass': payloads('scene', require_metal=True),
                 'image-filter': payloads('filter', require_metal=True), 'native-pass': native_payloads()}
        external = programs(args)
        passed = True
        seen = set()
        root = args.bin.resolve()
        consumers = dict(CONSUMERS)
        if args.external:
            # The external-image probe blits into a texture. It does not own
            # the inline callback probe's MSL, even though both use NativePass.
            consumers[METAL_EXTERNAL_PROBE] = ()
        for relative, owners in consumers.items():
            path = root / relative
            info = path.stat()
            identity = info.st_dev, info.st_ino
            if not path.is_file() or path.resolve() != path or identity in seen:
                raise ValueError(f'{path}: expected a distinct consumer binary')
            seen.add(identity)
            expected = {name: name in owners for name in fixed}
            passed &= check_consumer(path, 'macos', expected, fixed, external)
        return 0 if passed else 1
    except (OSError, ValueError, OverflowError) as error:
        print(f'Cannot verify Metal consumers: {error}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
