"""Synthetic Darwin link inputs and compilation records; no native link or GPU."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/ci'))
from check_scene_consumers import PACKAGES
from size_tools.metal_darwin import ENTRIES, ownership

HELLO = 'hello-window/hello_window'
GRAPH = 'tests-render-graph/lab_graph_probe'
NATIVE = 'tests-native-pass/lab_native_probe'
EXTERNAL = 'tests-external-metal/lab_metal_external_probe'
PROGRAMS = {
    HELLO: ('examples/hello_window/main.cpp', ()),
    'example-scene3d/lab_scene3d': ('examples/scene3d/main.cpp', ('scene-pass', 'scene3d')),
    'tests-filters/lab_filter_probe': ('tests/filters/native.cpp', ('image-filter',)),
    'tests-meshes/lab_mesh_probe': ('tests/meshes/native.cpp', ('mesh-pass',)),
    'tests-compute/lab_compute_probe': ('tests/compute/native.cpp', ('compute',)),
    GRAPH: ('tests/render_graph/native.cpp', ('render-graph', 'mesh-pass', 'compute', 'image-filter')),
    NATIVE: ('tests/native_pass/native.cpp', ('native-pass', 'native-metal')),
    EXTERNAL: ('tests/external_metal/native.cpp', ('native-pass', 'external-metal')),
}
SUPPORT = {
    NATIVE: ('tests/native_pass/probe_metal.mm',),
    EXTERNAL: ('tests/external_metal/provider_metal.mm', 'tests/external_metal/queue_metal.mm'),
}
SHIM = 'obj/mcpp_ios_init.o'
METAL = 'src/renderer/metal'


def sources(folder, pattern):
    return sorted(p.relative_to(ROOT).as_posix() for p in (ROOT / folder).glob(pattern))


def object_path(package, source):
    path = Path(source).with_suffix('.o')
    tail = '__ws/' + path.as_posix() if source.startswith('src/') else path.name
    return f'obj/cgpui_{package}/1234abcd/{tail}'


def objects(name):
    entry, packages = PROGRAMS[name]
    owner = name.split('/')[0]
    rows = {object_path(owner, source): dict(source=source) for source in (entry, *SUPPORT.get(name, ()))}
    for source in (*sources(METAL, '*.mm'), METAL + '/metal_pass_plan.cpp', METAL + '/metal_external_batch.cpp'):
        rows[object_path('renderer-metal', source)] = dict(source=source)
    for package in packages:
        for source in sources(PACKAGES[package], '*.cpp'):
            rows[object_path(package, source)] = dict(source=source)
    return rows


class MetalReleaseInputs(unittest.TestCase):
    def test_all_eight_consumers_with_and_without_initializer(self):
        self.assertEqual(ENTRIES, {name: entry for name, (entry, _) in PROGRAMS.items()})
        for name, (_, packages) in PROGRAMS.items():
            rows = objects(name)
            expected = dict.fromkeys(PACKAGES, 0)
            for package in packages:
                expected[package] = len(sources(PACKAGES[package], '*.cpp'))
                self.assertGreater(expected[package], 0)
            for extra in ({}, {SHIM: dict(source=None)}):
                with self.subTest(name=name, initializer=bool(extra)):
                    records = {**extra, **rows}
                    counts = ownership(ROOT, name, list(records), records)
                    self.assertEqual({key: counts[key] for key in PACKAGES}, expected)

    def test_only_initial_shim_can_lack_a_source(self):
        rows = objects(HELLO)
        with self.assertRaises(ValueError):
            ownership(ROOT, HELLO, [*rows, SHIM], {**rows, SHIM: dict(source=None)})
        for key in (next(iter(rows)), object_path('renderer-metal', METAL + '/metal_frame.mm')):
            with self.subTest(key=key), self.assertRaises(ValueError):
                ownership(ROOT, HELLO, list(rows), {**rows, key: dict(source=None)})

    def test_duplicate_helper_or_renderer_object(self):
        rows = objects(EXTERNAL)
        helper = object_path('tests-external-metal', SUPPORT[EXTERNAL][0])
        for key in (helper, object_path('renderer-metal', METAL + '/metal_external_batch.cpp')):
            with self.subTest(key=key), self.assertRaises(ValueError):
                ownership(ROOT, EXTERNAL, [*rows, key], rows)

    def test_missing_entry_support_backend_or_optional_object_even_if_compiled(self):
        for name in PROGRAMS:
            rows = objects(name)
            for key, row in rows.items():
                source = row['source']
                if source.startswith(METAL + '/') and source.endswith('.mm') and not source.endswith('/metal_frame.mm'):
                    continue
                with self.subTest(name=name, missing=key), self.assertRaises(ValueError):
                    ownership(ROOT, name, [obj for obj in rows if obj != key], rows)

    def test_repackaged_objects(self):
        for name, source in ((GRAPH, sources(PACKAGES['compute'], '*.cpp')[0]),
                             (HELLO, METAL + '/metal_frame.mm'), (NATIVE, SUPPORT[NATIVE][0]),
                             (EXTERNAL, PROGRAMS[EXTERNAL][0])):
            rows = objects(name)
            key = next(obj for obj in rows if rows[obj]['source'] == source)
            rows[object_path('renderer', source)] = rows.pop(key)
            with self.subTest(source=source), self.assertRaises(ValueError):
                ownership(ROOT, name, list(rows), rows)

    def test_swapped_compilation_records_preserve_source_set_but_not_ownership(self):
        for name, first, second in ((EXTERNAL, *SUPPORT[EXTERNAL]),
                                    (HELLO, METAL + '/metal_frame.mm', METAL + '/metal_device.mm'),
                                    (GRAPH, sources(PACKAGES['compute'], '*.cpp')[0],
                                     sources(PACKAGES['image-filter'], '*.cpp')[0])):
            rows = objects(name)
            a, b = [obj for obj, row in rows.items() if row['source'] in (first, second)]
            rows[a], rows[b] = rows[b], rows[a]
            with self.subTest(name=name), self.assertRaises(ValueError):
                ownership(ROOT, name, list(rows), rows)

    def test_s6_adapters_and_probe_sources_are_not_interchangeable(self):
        for target, other in ((NATIVE, EXTERNAL), (EXTERNAL, NATIVE)):
            rows = objects(target)
            for key, row in objects(other).items():
                if key not in rows:
                    with self.subTest(target=target, leak=key), self.assertRaises(ValueError):
                        ownership(ROOT, target, [*rows, key], {**rows, key: row})

    def test_non_metal_adapters_backends_and_unrequested_passes(self):
        for name, package, source in (
                (HELLO, 'native-pass', 'src/renderer/native/native_pass.cpp'),
                (GRAPH, 'renderer-vulkan', 'src/renderer/vulkan/vulkan_renderer.cpp'),
                (HELLO, 'renderer-windows', 'src/renderer/dx12/dx12_renderer.cpp'),
                (NATIVE, 'native-dx12', 'src/renderer/native_dx12/native_dx12.cpp'),
                (NATIVE, 'native-vulkan', 'src/renderer/native_vulkan/native_vulkan.cpp'),
                (EXTERNAL, 'external-dx12', 'src/renderer/external_dx12/external_dx12.cpp'),
                (EXTERNAL, 'external-vulkan', 'src/renderer/external_vulkan/external_vulkan.cpp')):
            rows = objects(name)
            rows[object_path(package, source)] = dict(source=source)
            with self.subTest(name=name, package=package), self.assertRaises(ValueError):
                ownership(ROOT, name, list(rows), rows)


if __name__ == '__main__':
    unittest.main()
