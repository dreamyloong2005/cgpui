"""B2: hold the complete MSVC Release object set fixed across link trials."""
from hashlib import sha256
from pathlib import Path

from . import studio_build
from .build import ROOT
from .consumers import select_artifacts
from .studio_links import NAMES, check_imports
from .studio_msvc_files import digest
from .studio_msvc_inputs import inspect_inputs
from .studio_msvc_link import FLAGS, link
from .svg_stage import probe_edges
from .svg_targets import targets


def comparison(rows):
    if rows.keys() != FLAGS.keys():
        raise ValueError('Incomplete MSVC linker controls')
    sizes = {key: row['exe_bytes'] for key, row in rows.items()}
    if any(type(n) is not int or n <= 0 for n in sizes.values()):
        raise ValueError('Invalid MSVC binary length')
    # Do not add independent savings. Both modes remove some of the
    # same code. Report each switch with the other switch on AND off.
    return dict(ref_without_icf=sizes['none'] - sizes['ref'],
                ref_with_icf=sizes['icf'] - sizes['both'],
                icf_without_ref=sizes['none'] - sizes['icf'],
                icf_with_ref=sizes['ref'] - sizes['both'],
                combined=sizes['none'] - sizes['both'],
                saving_vs_release=sizes['release'] - sizes['both'],
                pdb_image_overhead=sizes['pdb'] - sizes['both'],
                same_release_image=(rows['release']['normalized_pe_sha256'] ==
                                    rows['both']['normalized_pe_sha256']))


def check_files(root, programs, *, modes=FLAGS):
    names = set(targets(True)[1])
    if programs.keys() != names or any(p.keys() != set(modes) for p in programs.values()):
        raise ValueError('Incomplete staged MSVC trial')
    for mode in modes:
        folder = root / mode
        if {p.name for p in folder.iterdir()} != {n + '.exe' for n in names}:
            raise ValueError('Unexpected files in runtime directory')
        for name, rows in programs.items():
            path = folder / (name + '.exe')
            if digest(path) != rows[mode]['exe_sha256']:
                raise ValueError(f'Changed staged image: {mode}/{name}')
            if mode == 'pdb':
                pdb = root / 'symbols' / (name + '.pdb')
                if digest(pdb) != rows[mode]['pdb']['sha256']:
                    raise ValueError(f'Changed external symbols: {name}')


def measure(root, linker, symbolizer):
    members, outputs = targets(True)
    version, data, database = studio_build.release(members, jobs=1)
    config = data['configuration']
    if config['triple'] != 'x86_64-pc-windows-msvc':
        raise ValueError('Expected a Windows MSVC x64 Release build')
    target = Path(config['outputDir']).resolve(strict=True)
    selected = select_artifacts(data, ROOT / 'target', outputs)
    graph = target / 'build.ninja'
    original = graph.read_bytes()
    edges = probe_edges(original.decode('utf-8'), True)
    if set(edges) != set(outputs) or any(
            path != target / 'bin' / outputs[name] / path.name for name, path in selected.items()):
        raise ValueError('Unexpected MSVC artifact or graph')
    sources = inspect_inputs(target, edges, database, linker)
    binaries = {name: digest(path) for name, path in selected.items()}
    tools = (linker, linker.with_name('cl.exe'), linker.with_name('dumpbin.exe'), symbolizer)
    hashes = {p.name: digest(p) for p in tools}
    programs = {}
    (root / 'symbols').mkdir()
    for mode in FLAGS:
        (root / mode).mkdir()
        (root / 'diagnostics' / mode).mkdir(parents=True)
    for name, edge in edges.items():
        print('Linking', name, len(edge.objects), 'objects', flush=True)
        image = selected[name].read_bytes()
        if sha256(image).hexdigest() != binaries[name]:
            raise ValueError('Release changed before replay')
        programs[name] = {mode: link(root, target, edge, linker, symbolizer, name, mode, image)
                          for mode in FLAGS}
    if (graph.read_bytes() != original or sources != inspect_inputs(target, edges, database, linker)
            or hashes != {p.name: digest(p) for p in tools}
            or binaries != {name: digest(p) for name, p in selected.items()}):
        raise ValueError('Build inputs, graph, tools or Release output changed during measurement')
    for mode in FLAGS:
        check_imports({name: programs[name][mode] for name in NAMES})
    check_files(root, programs)
    return dict(schema='cgpui.studio.msvc-link.v1', mcpp=version, profile=config['profile'],
                triple=config['triple'], fingerprint=config['fingerprint'], members=members,
                tools_sha256=hashes, graph_sha256=sha256(original).hexdigest(), objects=sources,
                links={n: dict(objects=e.objects, libraries=e.libraries) for n, e in edges.items()},
                linker_flags=FLAGS, programs=programs,
                comparison={n: comparison(rows) for n, rows in programs.items()},
                link_time_scope='one diagnostic /MAP replay per mode, link.exe only',
                release_accepted=False, clean_build=False)
