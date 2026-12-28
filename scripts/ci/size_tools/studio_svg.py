"""Opt-in B1/B2 experiment: change archive membership only, never the workspace."""
from hashlib import sha256
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from . import windows
from .build import ROOT
from .compare import pe_diff
from .image_codec_links import codec_links
from .studio_links import COMMON, validate_link
from .studio_maps import relink, verified_edges
from .studio_ninja import link_edges
from .studio_pe import verify_relink
from .studio_symbols import functions

CONTROLS = ('svg_lunasvg_rasterization_test', 'svg_image_upload_integration_test',
            'svg_raster_cache_test', 'svg_rasterization_plan_test',
            'svg_recolor_tint_test', 'svg_viewport_scaling_test')
HANDLERS = {'svg_asset_decode_lunasvg', 'svg_asset_rasterization', 'svg_image_upload',
            'svg_raster_cache', 'svg_raster_colorization', 'svg_rasterization',
            'svg_rasterization_lunasvg', 'svg_viewport_scaling'}


def groups(objects):
    vendors = [p for p in objects if p.startswith(('obj/vendor_lunasvg/', 'obj/vendor_plutovg/'))]
    handlers = [p for p in objects if p.startswith('obj/cgpui_renderer/') and Path(p).stem.startswith('svg_')]
    if ({Path(p).stem for p in handlers} != HANDLERS or len(vendors) != 21
            or len({Path(p).name.lower() for p in vendors + handlers}) != len(vendors + handlers)):
        raise ValueError('Review changed SVG object set before comparing archive variants')
    return dict(vendors=vendors, with_handlers=vendors + handlers)


def controls(root, linker, scratch):
    """Verify the ordinary test links before trying either alternative archive."""
    command = ['pwsh', '-NoProfile', '-File', 'scripts/dev/test.ps1', '--profile', 'release',
               '-p', 'tests/renderer', 'svg']
    run = subprocess.run(command, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=1200,
                         env=dict(os.environ, MCPP_JOBS='2', MCPP_COMPILE_COMMANDS=str(scratch / 'tests.json')))
    if run.returncode or any(name.encode() + b' ... ok' not in run.stdout for name in CONTROLS):
        raise ValueError(f'SVG tests did not pass; rerun {" ".join(command)}')
    graph = (root.parent / 'test.ninja').read_text('utf-8')
    targets = {f'bin/tests-renderer/{name}.exe': name for name in CONTROLS}
    allowed = (COMMON - {'cgpui_app', 'cgpui_renderer-windows'}) | {
        'cgpui_scene-pass', 'cgpui_image-filter', 'cgpui_tests-renderer'}
    edges = codec_links({name: validate_link(name, inputs, libraries, allowed)
                         for name, (inputs, libraries) in link_edges(graph, targets).items()})
    references = {}
    for name, edge in edges.items():
        original = root / 'tests-renderer' / (name + '.exe')
        replay = relink(linker, root.parent, scratch, name, edge.objects, edge.libraries)
        digest = verify_relink(original.read_bytes(), replay.read_bytes())
        references[name] = dict(exe_bytes=original.stat().st_size, normalized_pe_sha256=digest,
                                pe=windows.inspect(original, linker))
    return edges, references


def static_archive(linker, directory, folder, members):
    archive = folder / 'svg_group.lib'
    subprocess.run([linker.with_name('lib.exe'), '/nologo', f'/OUT:{archive}', *members],
                   cwd=directory, check=True, timeout=60, stdout=subprocess.PIPE)
    return archive


def initializer_rows(path):
    records = functions(path.read_bytes())
    return sum(init and obj.split(b':')[-1] in (b'graphics.obj', b'svgelement.obj')
               for _, obj, init in records)


def measure(linker, directory, folder, name, edge, baseline, members, archive):
    remaining = [obj for obj in edge.objects if obj not in members]
    exe = relink(linker, directory, folder, name, remaining, [str(archive), *edge.libraries])
    data = exe.read_bytes()
    size = len(data)
    delta = pe_diff(baseline, dict(exe_bytes=size, pe=windows.inspect(exe, linker)))
    if delta['added_imports'] or delta['removed_imports']:
        raise ValueError(f'PE imports changed in SVG trial: {name}')
    if name in CONTROLS:
        subprocess.run([exe], cwd=ROOT, check=True, timeout=30, stdout=subprocess.PIPE)
    return dict(exe_bytes=size, delta_bytes=size - baseline['exe_bytes'], pe_delta=delta,
                exe_sha256=sha256(data).hexdigest(), svg_initializer_rows=initializer_rows(exe.with_suffix('.map')))


def trial(root, inventory, linker):
    """Make both archives from the exact objects passed to all eleven Release consumers."""
    results = {}
    with TemporaryDirectory() as temp:
        scratch = Path(temp).resolve()
        positive, references = controls(root, linker, scratch)
        edges = codec_links(verified_edges(root, inventory) | positive)
        baselines = inventory['consumers'] | references
        variants = groups(positive[CONTROLS[0]].objects)
        if any(groups(edge.objects) != variants for edge in edges.values()):
            raise ValueError('Expected identical SVG objects in the examples and control')
        for variant, members in variants.items():
            folder = scratch / variant
            folder.mkdir()
            archive = static_archive(linker, root.parent, folder, members)
            rows = {name: measure(linker, root.parent, folder, name, edge, baselines[name], members, archive)
                    for name, edge in edges.items()}
            results[variant] = dict(archive_members=len(members), measurements=rows)
    return dict(controls=CONTROLS, control_baselines=references, controls_passed=True, variants=results,
                limitation='Only the SVG tests run. No example interaction, performance, SDK or package acceptance.')
