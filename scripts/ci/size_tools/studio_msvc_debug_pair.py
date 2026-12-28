"""Match a rebuilt CodeView graph to the independently pinned original Release graph."""
from dataclasses import dataclass
from hashlib import sha256
import json
from pathlib import Path

from . import studio_msvc_compare as compare
from .studio_msvc_debug_source import inventory
from .studio_msvc_evidence import fingerprint, inspect, ordered_links
from .studio_msvc_files import digest, read
from .studio_msvc_inputs import inspect_inputs
from .studio_msvc_source import LINES, MEMBERS
from .svg_stage import probe_edges


@dataclass
class Pair:
    directory: Path
    edges: dict
    records: dict
    release: dict
    lines: dict
    images: dict


def _pinned(path, checksum):
    raw = read(path)
    if sha256(raw).hexdigest() != checksum:
        raise ValueError(f'Changed pinned build report: {path.name}')
    return json.loads(raw)


def _check(folder, profile, expected, linker):
    receipt = expected['build']
    if 'ninja_log_sha256' not in receipt or receipt['triple'] != 'x86_64-pc-windows-msvc':
        raise ValueError('Expected an MSVC x64 build with pinned Ninja actions')
    row = inspect(folder, receipt['source_sha256'], profile, receipt, linker, configure=False)
    if fingerprint(row) != fingerprint(expected):
        raise ValueError(f'Changed {profile} build evidence')
    return row


def match(original, debug, profiles_sha, build_sha, linker):
    report = _pinned(original / 'profiles.json', profiles_sha)
    if (report['schema'] != 'cgpui.studio.msvc-profiles.v1' or report['configure_only'] is not False
            or report['release_accepted'] is not False or report['members'] != list(MEMBERS)
            or report['package'] != compare.PACKAGE):
        raise ValueError('Expected a compatible Windows profile matrix')
    compare.paired(report['runs'], configure=False)
    baseline = report['runs']['release']
    current = _pinned(debug / LINES / 'verified.json', build_sha)
    _, _, encoded = inventory(original, baseline['build']['source_sha256'])
    if sha256(encoded).hexdigest() != current['build']['source_sha256']:
        raise ValueError('Expected the original inputs plus only the CodeView profile')
    release = _check(original, 'release', baseline, linker)
    lines = _check(debug, LINES, current, linker)
    if (any(release[key] != lines[key] for key in (*compare.SAME, 'object_kinds', 'linker_switches'))
            or any(release['build'][k] != lines['build'][k] for k in ('mcpp', 'triple', 'cache', 'jobs'))
            or set(lines['compiler_switches']) != set(release['compiler_switches']) | {'/Z7'}):
        raise ValueError('Unmatched compilation, link order or toolchain')
    base = compare.stage(original, 'release', release, linker, verify_existing=True)
    if any(any(value != report['programs'][name]['release'][k] for k, value in item.items())
           for name, item in base.items()):
        raise ValueError('Changed original Release programs')
    source = debug / 'source'
    target = source / 'target/x86_64-windows-msvc' / lines['build']['directory']
    graph = read(target / 'build.ninja')
    database = read(debug / LINES / 'commands.json')
    if (sha256(graph).hexdigest() != lines['build']['graph_sha256']
            or sha256(database).hexdigest() != lines['build']['commands_sha256']):
        raise ValueError('Changed CodeView compilation database or link graph')
    edges = probe_edges(graph.decode('utf8'), True, profile=LINES, linker=linker)
    records = inspect_inputs(target, edges, json.loads(database), linker, source_root=source, profile=LINES)
    if ordered_links(edges) != lines['links_sha256'] or fingerprint(records) != lines['objects_sha256']:
        raise ValueError('Changed CodeView objects or links')
    return Pair(target, edges, records, release, lines, base)


def unchanged(pair, original, debug, profiles_sha, build_sha, linker):
    _check(original, 'release', pair.release, linker)
    _check(debug, LINES, pair.lines, linker)
    if (digest(original / 'profiles.json') != profiles_sha
            or digest(debug / LINES / 'verified.json') != build_sha):
        raise ValueError('Source reports changed during the trial')
