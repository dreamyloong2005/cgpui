"""Check G1/S2-S6 link inputs, embedded stages and user-supplied shader separation."""
import argparse
from pathlib import Path
import sys

from check_scene_consumers import inventory
from check_scene_shader_payloads import payloads
from offscreen_packages import COMPUTE_STAGES, MESH_STAGES, checksum, external_payloads
from offscreen_shader_inventory import check_consumer

CONSUMERS = {
    'hello-window/hello_window': (),
    'example-scene3d/lab_scene3d': ('scene-pass', 'scene3d'),
    'tests-filters/lab_filter_probe': ('image-filter',),
    'tests-meshes/lab_mesh_probe': ('mesh-pass',),
}
WITH_COMPUTE = {**CONSUMERS, 'tests-compute/lab_compute_probe': ('compute',)}
GRAPH_PROBE = {'tests-render-graph/lab_graph_probe': ('render-graph', 'mesh-pass', 'compute', 'image-filter')}
WITH_GRAPH = {**WITH_COMPUTE, **GRAPH_PROBE}
NATIVE_PROBE = 'tests-native-pass/lab_native_probe'
EXTERNAL_PROBE = 'tests-external-image/lab_external_image'
PRESSURE_PROBE = 'tests-external-image/lab_external_pressure'


def mesh_payloads(package):
    return external_payloads(package, b'CGMP', MESH_STAGES)


def compute_payloads(package):
    return external_payloads(package, b'CGCP', COMPUTE_STAGES)


def graph_payloads(package):
    return external_payloads(package, b'CGGM', MESH_STAGES)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--platform', required=True, choices=('windows', 'linux'))
    parser.add_argument('directory', type=Path, help='mcpp build directory with build.ninja and bin/')
    parser.add_argument('packages', type=Path, nargs='+', help='external S3 packages, not embedded')
    for option, stage in (('--compute', 'S4'), ('--graph', 'S5')):
        parser.add_argument(option, type=Path, action='append', default=[],
                            help=f'also require the {stage} probe and check this external {stage} package (repeatable)')
    parser.add_argument('--native', action='store_true', help='also check the S6 probe and native adapters')
    parser.add_argument('--external', action='store_true', help='check S6 external images too (requires --native)')
    parser.add_argument('--pressure', action='store_true',
                        help='also check the S6 external pressure binary (requires --external and --native)')
    args = parser.parse_args(argv)
    try:
        if args.pressure and not (args.external and args.native):
            raise ValueError('--pressure requires --external and --native')
        if args.external and not args.native:
            raise ValueError('--external requires --native')
        graph = (args.directory / 'build.ninja').read_text(encoding='utf-8')
        consumers = dict(WITH_COMPUTE if args.compute else CONSUMERS)
        if args.graph:
            consumers.update(GRAPH_PROBE)
        for enabled, probe, vk, dx in ((args.native, NATIVE_PROBE, 'native-vulkan', 'native-dx12'),
                                       (args.external, EXTERNAL_PROBE, 'external-vulkan', 'external-dx12')):
            if enabled:
                consumers[probe] = ('native-pass', vk) + ((dx,) if args.platform == 'windows' else ())
        if args.pressure:
            consumers[PRESSURE_PROBE] = consumers[EXTERNAL_PROBE]
        edges = inventory(graph, args.platform, consumers)
        fixed = {'scene-pass': payloads(), 'image-filter': payloads('filter')}
        external = [('S3', p.name, mesh_payloads(p)) for p in args.packages]
        external.extend(('S4', p.name, compute_payloads(p)) for p in args.compute)
        external.extend(('S5', p.name, graph_payloads(p)) for p in args.graph)
        for kind, name, shaders in external:
            if 'msl_vs' in shaders:
                raise ValueError(f'{kind} {name}: Metal programs require a macOS consumer')
            if args.platform == 'linux' and 'vk_vs' not in shaders:
                raise ValueError(f'{kind} {name}: Linux requires a Vulkan or dual-target package')
        passed = True
        for relative, counts in edges.items():
            path = args.directory / relative
            print(f'{relative} bytes={path.stat().st_size}', *(f'{k}={v}' for k, v in counts.items()))
            passed &= check_consumer(path, args.platform, counts, fixed, external)
        return 0 if passed else 1
    except (OSError, ValueError, OverflowError) as error:
        print(f'Cannot verify offscreen consumers: {error}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
