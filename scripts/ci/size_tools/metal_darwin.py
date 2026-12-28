"""Expected G1 and S2-S6 source and object ownership for native Metal builds."""
from collections import Counter
from pathlib import Path
import re

from check_metal_consumers import METAL_EXTERNAL_PROBE, NATIVE_PROBE
from check_offscreen_consumers import WITH_GRAPH
from check_scene_consumers import PACKAGES

ENTRIES = {
    'hello-window/hello_window': 'examples/hello_window/main.cpp',
    'example-scene3d/lab_scene3d': 'examples/scene3d/main.cpp',
    'tests-filters/lab_filter_probe': 'tests/filters/native.cpp',
    'tests-meshes/lab_mesh_probe': 'tests/meshes/native.cpp',
    'tests-compute/lab_compute_probe': 'tests/compute/native.cpp',
    'tests-render-graph/lab_graph_probe': 'tests/render_graph/native.cpp',
    NATIVE_PROBE: 'tests/native_pass/native.cpp',
    METAL_EXTERNAL_PROBE: 'tests/external_metal/native.cpp',
}
OWNERS = {**WITH_GRAPH, NATIVE_PROBE: ('native-pass', 'native-metal'),
          METAL_EXTERNAL_PROBE: ('native-pass', 'external-metal')}
HELPERS = {NATIVE_PROBE: {'tests/native_pass/probe_metal.mm'},
           METAL_EXTERNAL_PROBE: {'tests/external_metal/provider_metal.mm', 'tests/external_metal/queue_metal.mm'}}
METAL = 'src/renderer/metal'
FOREIGN = ('src/renderer/dx12/', 'src/renderer/vulkan/', 'src/renderer/win32_composition/')


def expected_sources(root, name):
    # The renderer itself owns the common Metal plans and device code.
    # Neither S6 factory is part of that directory.
    expected = {}
    for package in (*OWNERS[name], 'renderer-metal'):
        device = package == 'renderer-metal'
        folder = root / (METAL if device else PACKAGES[package])
        sources = list(folder.glob('*.mm' if device else '*.cpp'))
        if not sources:
            raise ValueError(f'Missing source directory for {package}')
        if device:
            sources.extend([folder / 'metal_pass_plan.cpp', folder / 'metal_external_batch.cpp'])
        for path in sources:
            expected[path.relative_to(root).as_posix()] = 'cgpui_' + package
    return expected


def ownership(root, name, inputs, objects):
    required = expected_sources(root, name)
    helpers = {ENTRIES[name]} | HELPERS.get(name, set())
    support = set(ENTRIES.values()).union(*HELPERS.values())
    entry_owner = 'cgpui_' + name.split('/')[0]
    prefixes = tuple(folder + '/' for folder in (*PACKAGES.values(), METAL))
    counts = Counter(dict.fromkeys(PACKAGES, 0))
    for index, obj in enumerate(inputs):
        source = objects[obj]['source']
        if not index and obj == 'obj/mcpp_ios_init.o' and source is None:
            continue
        package = obj.split('/')[1]
        if not source:
            raise ValueError(f'{name}: missing source for {obj}')
        if source in support:
            if source not in helpers or package != entry_owner or Path(obj).stem != Path(source).stem:
                raise ValueError(f'{name}: unexpected entry or Metal helper {obj}')
            helpers.remove(source)
        if source.startswith('tests/') and package != entry_owner:
            raise ValueError(f'{name}: foreign test input {obj}')
        kind = package.removeprefix('cgpui_')
        if ((kind.startswith('renderer-') and kind != 'renderer-metal') or source.startswith(FOREIGN)
                or any('/__ws/' + prefix in obj for prefix in FOREIGN)):
            raise ValueError(f'{name}: foreign device implementation {obj}')
        if (kind not in PACKAGES and kind != 'renderer-metal' and not source.startswith(prefixes)
                and not any('/__ws/' + prefix in obj for prefix in prefixes)):
            continue
        tail = '/__ws/' + Path(source).with_suffix('.o').as_posix()
        if (required.pop(source, None) != package or not re.fullmatch(
                r'obj/' + re.escape(package) + '/[0-9a-f]+' + re.escape(tail), obj)):
            raise ValueError(f'{name}: misplaced Metal input {obj} from {source}')
        counts[kind] += 1
    if required or helpers:
        raise ValueError(f'{name}: missing Metal inputs {sorted(required.keys() | helpers)}')
    return dict(counts)
