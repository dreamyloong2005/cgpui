"""Match an isolated MSVC run to its exact configuration, object order and inputs."""
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import re

from . import studio_msvc_inputs as inputs
from .studio_msvc_commands import normalized, selected
from .studio_msvc_files import digest, read
from .studio_msvc_objects import object_kinds
from .studio_msvc_source import BUILD_PROFILES, check
from .svg_stage import configured_edges, probe_edges
from .svg_targets import targets


def fingerprint(value):
    return sha256(json.dumps(value, sort_keys=True, separators=(',', ':')).encode()).hexdigest()


def ordered_links(edges):
    # Order and repeats matter even for the explicit Windows system libraries.
    return {name: fingerprint([[normalized(obj) for obj in edge.objects], edge.libraries])
            for name, edge in edges.items()}


def timings(raw, edges, outputs):
    """Ninja v6 and v7 use the same five fields for the selected actions."""
    header, *rows = raw.decode('utf-8').splitlines()
    if header not in ('# ninja log v6', '# ninja log v7'):
        raise ValueError('Unknown Ninja log format')
    bins = {f'bin/{owner}/{name}.exe': name for name, owner in outputs.items()}
    expected = set(selected(edges)) | bins.keys()
    actions = {}
    # mcpp may start a separate scan phase before compiling. Only compare
    # the selected objects and links, all in one single-job build phase.
    previous_end = 0
    for row in rows:
        start, end, stamp, path, command = row.split('\t')
        if path not in expected:
            continue
        if (path in actions or not previous_end <= int(start) < int(end)
                or not re.fullmatch('[0-9]+', stamp) or not re.fullmatch('[0-9a-fA-F]{1,16}', command)):
            raise ValueError('Repeated or invalid Ninja action')
        actions[path] = int(start), int(end)
        previous_end = int(end)
    if actions.keys() != expected:
        raise ValueError('Missing build or link action in Ninja log')
    links = {}
    for path, name in bins.items():
        start, end = actions[path]
        if any(actions[obj][1] > start for obj in edges[name].objects):
            raise ValueError('Link precedes compilation')
        links[name] = end - start
    return dict(link_action_ms=links, ninja_log_version=header.split()[-1],
                ninja_log_sha256=sha256(raw).hexdigest())


def tool_ids(linker):
    return {name: digest(linker.with_name(name)) for name in ('cl.exe', 'link.exe', 'dumpbin.exe')}


def inspect(folder, identity, profile, receipt, linker, *, configure):
    if (profile not in BUILD_PROFILES or receipt['profile'] != profile or receipt['source_sha256'] != identity
            or receipt['configure_only'] is not configure or receipt['cache'] != 'local' or receipt['jobs'] != 1
            or not re.fullmatch('[a-f0-9]{16}', receipt['directory'])):
        raise ValueError('Unexpected MSVC build receipt')
    check(folder, identity)
    source = folder / 'source'
    directory = source / 'target/x86_64-windows-msvc' / receipt['directory']
    db = read(folder / profile / 'commands.json')
    graph = read(directory / 'build.ninja')
    if (sha256(db).hexdigest() != receipt['commands_sha256']
            or sha256(graph).hexdigest() != receipt['graph_sha256']
            or receipt != json.loads(read(folder / profile / 'receipt.json'))):
        raise ValueError('Changed MSVC graph, commands or receipt')
    graph = graph.decode('utf8')
    database = json.loads(db)
    edges = (configured_edges(graph, profile=profile, linker=linker) if configure
             else probe_edges(graph, True, profile=profile, linker=linker))
    opts = dict(source_root=source, profile=profile)
    commands = inputs.all_commands(directory, database, linker, **opts)
    chosen = inputs.common_commands(directory, edges, database, linker, **opts)
    counts = Counter(Path(row['file']).suffix for row in database)
    if set(counts) != {'.cpp', '.c'}:
        raise ValueError('Expected both C and C++ compilations')
    row = dict(build=receipt, tools_sha256=tool_ids(linker), all_commands_sha256=commands,
               selected_commands_sha256=chosen, languages=dict(counts), links_sha256=ordered_links(edges),
               unique_objects=len(selected(edges)), references=sum(len(e.objects) for e in edges.values()),
               compiler_switches=sorted(inputs.PROFILES[profile] | inputs.REQUIRED),
               linker_switches=['/LTCG'] if profile == 'ship-lto' else [])
    if configure:
        if 'programs' in receipt:
            raise ValueError('Unexpected programs in a configuration')
        return row
    outputs = targets(True)[1]
    if edges.keys() != outputs.keys() or receipt['programs'].keys() != outputs.keys():
        raise ValueError('Incomplete Windows desktop program set')
    records = inputs.inspect_inputs(directory, edges, database, linker, **opts)
    row.update(object_kinds=object_kinds(directory, records, profile=profile),
               objects_sha256=fingerprint(records), object_bytes=sum(item['bytes'] for item in records.values()),
               **timings(read(directory / '.ninja_log'), edges, outputs))
    if 'ninja_log_sha256' not in receipt:
        # Historical builds still require complete, ordered actions. A digest
        # computed only at inspection time is not evidence of link duration.
        del row['link_action_ms']
    elif receipt['ninja_log_sha256'] != row['ninja_log_sha256']:
        raise ValueError('Ninja log changed after the MSVC build')
    for name, owner in outputs.items():
        if digest(directory / 'bin' / owner / (name + '.exe')) != receipt['programs'][name]:
            raise ValueError('Changed desktop executable')
    return row
