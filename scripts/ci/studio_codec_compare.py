"""B1: compare trusted embedded/split MSVC Release trial folders, without launching programs."""
import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
from tempfile import TemporaryDirectory

from size_tools import studio_codec_pair as pair, studio_maps, windows
from size_tools.studio_links import check_imports
from size_tools.studio_msvc_compare import archives, PACKAGE
from size_tools.studio_msvc_evidence import inspect
from size_tools.studio_msvc_files import digest, read, save
from size_tools.studio_pe import verify_relink
from size_tools.svg_stage import probe_edges
from size_tools.svg_targets import targets


@dataclass
class Trial:
    evidence: dict
    files: dict
    commands: tuple[Path, list]
    directory: Path
    edges: dict


def trial(folder, identity, linker):
    evidence = folder / 'release'
    receipt = json.loads(read(evidence / 'receipt.json'))
    row = inspect(folder, identity, 'release', receipt, linker, configure=False)
    files = json.loads(read(folder / 'inputs.json'))['files']
    source = folder / 'source'
    directory = source / 'target/x86_64-windows-msvc' / receipt['directory']
    graph = directory / 'build.ninja'
    commands = evidence / 'commands.json'
    if digest(graph) != receipt['graph_sha256'] or digest(commands) != receipt['commands_sha256']:
        raise ValueError('Trial inputs changed before reading link order')
    edges = probe_edges(read(graph).decode(), True, linker=linker)
    return Trial(row, files, (source, json.loads(read(commands))), directory, edges)


def measure(scratch, linker, name, owner, run, positions=None):
    directory = run.directory
    edge = run.edges[name]
    binary = directory / 'bin' / owner / (name + '.exe')
    raw = read(binary)
    facts = archives(binary.name, raw)
    if facts['exe_sha256'] != run.evidence['build']['programs'][name]:
        raise ValueError(f'Changed Release program: {name}')
    facts['pe'] = windows.inspect(binary, linker)
    replay = studio_maps.relink(linker, directory, scratch, name, edge.objects, edge.libraries)
    verify_relink(raw, read(replay))
    facts['map_sha256'] = digest(replay.with_suffix('.map'))
    if positions is None:
        return facts
    # Change only the object order; use a separate directory with the same EXE name.
    restored = pair.restore_order(edge.objects, positions)
    replay = studio_maps.relink(linker, directory, scratch / 'control', name, restored, edge.libraries)
    control = archives(replay.name, read(replay))
    control.update(pe=windows.inspect(replay, linker), map_sha256=digest(replay.with_suffix('.map')))
    return facts, control


def compare(embedded, split, output):
    if os.name != 'nt' or any(os.getenv(name) for name in ('CL', '_CL_', 'LINK', '_LINK_')):
        raise ValueError('Use an x64 MSVC developer shell without flag overrides')
    linker = studio_maps.preflight(output)
    runs = [trial(*item, linker) for item in (embedded, split)]
    a, b = runs
    if (any(a.evidence[k] != b.evidence[k] for k in ('tools_sha256', 'languages', 'unique_objects', 'references'))
            or any(a.evidence['build'][k] != b.evidence['build'][k] for k in ('mcpp', 'triple'))):
        raise ValueError('Unmatched MSVC trials')
    pair.sources(a.files, b.files)
    pair.compilations(a.commands, b.commands)
    positions = pair.links(a.edges, b.edges)
    programs = {}
    with TemporaryDirectory(dir=output.parent.resolve()) as temp:
        scratch = Path(temp)
        for part in ('embedded', 'split', 'split/control'):
            (scratch / part).mkdir()
        for name, owner in targets(True)[1].items():
            base = measure(scratch / 'embedded', linker, name, owner, a)
            leaf, control = measure(scratch / 'split', linker, name, owner, b, positions[name])
            change = pair.delta(base, leaf, control)
            programs[name] = dict(embedded=base, split=leaf, reordered=control, positions=positions[name], delta=change)
            print(name, base['exe_bytes'], leaf['exe_bytes'], control['exe_bytes'], flush=True)
    for mode in ('embedded', 'split', 'reordered'):
        check_imports({name: row[mode] for name, row in programs.items()})
    for (folder, identity), run in zip((embedded, split), runs, strict=True):
        if inspect(folder, identity, 'release', run.evidence['build'], linker, configure=False) != run.evidence:
            raise ValueError('Build evidence changed during codec comparison')
    return save(output, dict(schema='cgpui.studio.codec.v1', package=PACKAGE, release_accepted=False,
                             embedded=a.evidence, split=b.evidence, programs=programs))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for side in ('embedded', 'split'):
        parser.add_argument('--' + side, nargs=2, metavar=('FOLDER', 'INPUTS_SHA256'), required=True)
    parser.add_argument('output', type=Path)
    cli = parser.parse_args()
    print(compare((Path(cli.embedded[0]).resolve(), cli.embedded[1]),
                  (Path(cli.split[0]).resolve(), cli.split[1]), cli.output))
