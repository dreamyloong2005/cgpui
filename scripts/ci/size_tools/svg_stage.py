"""Create an isolated MSVC archive variant and a byte-checked Release reference."""
from hashlib import sha256
from pathlib import Path
import re
import shutil
from tempfile import TemporaryDirectory

from . import studio_build, studio_svg, windows
from .build import ROOT, compiler_settings
from .consumers import select_artifacts
from .image_codec_links import codec_links
from .studio_links import COMMON, checked_edges, expected, validate_link
from .studio_maps import relink
from .studio_ninja import check_toolchain, link_edges
from .studio_pe import verify_relink
from .svg_targets import MEMBER, NAMES, PROBES, STUDIO, targets


def configured_edges(graph, *, profile, linker):
    """mcpp --configure-only describes ten examples, not a runnable desktop matrix."""
    check_toolchain(graph, linker)
    outputs = {f'bin/{owner}/{name}.exe': name for name, owner in targets(True)[1].items()}
    examples = {path: n for path, n in outputs.items() if n in NAMES and n != 'lab_empty'}
    excluded = outputs.keys() - examples.keys()
    if any(line.split()[1].rstrip(':') in excluded for line in graph.splitlines() if line.startswith('build bin/')):
        raise ValueError('Unexpected runtime target in configure-only graph')
    return codec_links({name: validate_link(name, objects, libraries, expected(name))
                        for name, (objects, libraries) in link_edges(graph, examples, profile=profile).items()})


def _probe_inputs(edge, entry):
    """Compare the ordered inputs, masking only the validated probe entry point."""
    own = [obj for obj in edge.objects if obj.startswith('obj/cgpui_tests-svg-windows/')]
    directory = own[0].rsplit('/', 1)[0]  # validate_link already requires this owner.
    main = f'{directory}/{entry}.obj'
    if (not re.fullmatch(r'obj/cgpui_tests-svg-windows/[0-9a-f]{8}', directory)
            or set(own) != {main, f'{directory}/window.obj', f'{directory}/trace.obj'}
            or len({obj.casefold() for obj in edge.objects}) != len(edge.objects)):
        raise ValueError(f'Unexpected image probe inputs: {entry}')
    return [directory if obj == main else obj for obj in edge.objects], edge.libraries


def _studio_inputs(app, probe):
    main = [obj for obj in app.objects if re.fullmatch(r'obj/cgpui_example-studio/[0-9a-f]{8}/main\.obj', obj)]
    own = [obj for obj in probe.objects if obj.startswith('obj/cgpui_tests-studio/')]
    if (len(main) != 1 or len(own) != 2
            or not re.fullmatch(r'obj/cgpui_tests-studio/[0-9a-f]{8}/native\.obj', own[0])
            or own[1] != own[0].removesuffix('native.obj') + 'stream_probe.obj'
            or [obj for obj in probe.objects if obj not in own] != [obj for obj in app.objects if obj not in main]
            or probe.libraries != app.libraries):
        raise ValueError('Expected the native Studio probe and matching application inputs')


def probe_edges(graph, studio, *, profile='release', linker=None):
    if linker is not None:
        check_toolchain(graph, linker)
    targets = {f'bin/tests-svg-windows/{name}.exe': name for name in PROBES.values()}
    if studio:
        targets[f'bin/tests-studio/{STUDIO}.exe'] = STUDIO
    edges = {}
    for name, (objects, libraries) in link_edges(graph, targets, profile=profile).items():
        if name == STUDIO:
            allowed = expected('lab_studio') | {'cgpui_tests-studio'}
            edges[name] = validate_link('lab_studio', objects, libraries, allowed)
        else:
            edges[name] = validate_link(name, objects, libraries, COMMON | {'cgpui_tests-svg-windows'})
    if studio:
        edges.update(checked_edges(graph, profile=profile))
    codec_links(edges)
    if _probe_inputs(edges[PROBES['bitmap']], 'bitmap') != _probe_inputs(edges[PROBES['svg']], 'vector'):
        raise ValueError('Probe links must differ only by entry point')
    if studio:
        _studio_inputs(edges['lab_studio'], edges[STUDIO])
    return edges


def reference(linker, target, source, scratch, edge, dest):
    original = source.read_bytes()
    replay = relink(linker, target, scratch, source.stem, edge.objects, edge.libraries)
    digest = verify_relink(original, replay.read_bytes())
    dest.write_bytes(original)
    return dict(exe_bytes=len(original), exe_sha256=sha256(original).hexdigest(),
                normalized_pe_sha256=digest, pe=windows.inspect(dest, linker),
                svg_initializer_rows=studio_svg.initializer_rows(replay.with_suffix('.map')))


def stage(folder, studio, linker):
    members, outputs = targets(studio)
    version, data, database = studio_build.release(members)
    config = data['configuration']
    if config['triple'] != 'x86_64-pc-windows-msvc':
        raise ValueError('Expected Windows x64 MSVC')
    binaries = select_artifacts(data, ROOT / 'target', outputs)
    target = Path(config['outputDir']).resolve()
    graph = (target / 'build.ninja').read_bytes()
    edges = probe_edges(graph.decode('utf-8'), studio)
    for name, path in binaries.items():
        if path != target / 'bin' / outputs[name] / (name + '.exe'):
            raise ValueError(f'Unexpected program path: {path}')
    settings = [compiler_settings(database, ROOT / MEMBER / (name + '.cpp'))
                for name in ('bitmap', 'vector', 'trace', 'window')]
    compiler, flags = settings[0]
    if (compiler.name.lower() != 'cl.exe' or not {'/MT', '/O2', '/DNDEBUG'} <= set(flags)
            or any(entry != settings[0] for entry in settings)):
        raise ValueError('Expected matching Release probe flags')
    group = studio_svg.groups(edges[PROBES['svg']].objects)['with_handlers']
    if any(studio_svg.groups(edge.objects)['with_handlers'] != group for edge in edges.values()):
        raise ValueError('Expected the same SVG objects in every program')
    (folder / 'release').mkdir()
    (folder / 'archive').mkdir()
    results = {}
    with TemporaryDirectory() as temporary:
        work = Path(temporary).resolve()
        archive = studio_svg.static_archive(linker, target, work, group)
        for name, edge in edges.items():
            source = binaries[name]
            baseline = reference(linker, target, source, work, edge, folder / 'release' / source.name)
            candidate = studio_svg.measure(linker, target, work, name, edge, baseline, group, archive)
            if baseline['svg_initializer_rows'] != 2 or candidate['svg_initializer_rows'] != (
                    2 if name == PROBES['svg'] else 0):
                raise ValueError(f'Unexpected LunaSVG initializer retention in {name}')
            shutil.copyfile(work / source.name, folder / 'archive' / source.name)
            results[name] = dict(release=baseline, archive=candidate)
    return dict(mcpp=version, profile=config['profile'], triple=config['triple'], fingerprint=config['fingerprint'],
                members=members, probe_compile_flags=flags, graph_sha256=sha256(graph).hexdigest(), programs=results)
