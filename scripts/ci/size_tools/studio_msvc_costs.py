"""Measure one diagnostic link.exe /MAP replay per freshly built Windows program."""
from hashlib import sha256
import os
from pathlib import Path
from tempfile import TemporaryDirectory

from .studio_maps import check_default_symbol
from .studio_msvc_compare import paired
from .studio_msvc_evidence import inspect, ordered_links
from .studio_msvc_files import digest, read, save
from .studio_msvc_link import replay_map, save_map
from .studio_msvc_matrix import check_files
from .studio_msvc_source import PROFILES
from .studio_msvc_text import describe
from .studio_pe import verify_relink
from .svg_stage import probe_edges
from .svg_targets import targets


def _verify(folder, profile, row, linker):
    build = row['build']
    fresh = inspect(folder, build['source_sha256'], profile, build, linker, configure=False)
    if fresh != row:
        raise ValueError(f'Changed link inputs or build evidence: {profile}')


def profile_costs(folder, profile, row, linker, *, text_ranges=False, diagnostics=None):
    """Keep diagnostic binaries inside scratch storage, separate from runtime originals."""
    if profile not in PROFILES or any(os.getenv(k) for k in ('LINK', '_LINK_')):
        raise ValueError('Unknown profile or MSVC link overrides')
    _verify(folder, profile, row, linker)
    build = row['build']
    target = folder / 'source/target/x86_64-windows-msvc' / build['directory']
    raw = read(target / 'build.ninja')
    if sha256(raw).hexdigest() != build['graph_sha256']:
        raise ValueError('Changed link graph')
    edges = probe_edges(raw.decode('utf8'), True, profile=profile, linker=linker)
    if ordered_links(edges) != row['links_sha256'] or edges.keys() != targets(True)[1].keys():
        raise ValueError('Changed ordered inputs for link costs')
    destination = diagnostics if diagnostics is not None else folder
    diag = destination / profile / 'link-costs'
    diag.mkdir()
    ltcg = profile == 'ship-lto'
    costs = {}
    for name, edge in edges.items():
        original = read(folder / 'windows' / profile / (name + '.exe'))
        stamp = sha256(original).hexdigest()
        if stamp != build['programs'][name]:
            raise ValueError(f'Changed program before diagnostic link: {profile}/{name}')
        with TemporaryDirectory(dir=destination) as tmp:
            replay, mapping, stats = replay_map(Path(tmp), target, edge, linker, diag, name, ltcg=ltcg)
        normalized = verify_relink(original, replay)
        record = save_map(diag, name, mapping, edge, check_default_symbol(name), ltcg=ltcg)
        if text_ranges:
            record['text_ranges'] = describe(original, mapping, edge.objects, ltcg=ltcg)
        costs[name] = dict(exe_sha256=stamp, normalized_pe_sha256=normalized, link=stats,
                           map_gz_sha256=digest(diag / (name + '.map.gz')),
                           log_sha256=digest(diag / (name + '.log')), **record)
    return costs


def collect(folder, runs, linker, programs, checksum, *, text_ranges=False, diagnostics=None):
    """Use in-memory evidence from this invocation only; no replay of saved reports."""
    paired(runs, configure=False)
    # A failed diagnostic may leave complete profiles and partial MAPs.
    # Never mix those with a fresh measurement or change the original cwd.
    destination = folder
    if diagnostics is not None:
        if (not diagnostics.is_absolute() or diagnostics.parent.resolve(strict=True) != diagnostics.parent
                or diagnostics.parent not in (folder, folder.parent)):
            raise ValueError('Expected a new diagnostic directory beside or under the trial')
        diagnostics.mkdir()
        destination = diagnostics
        for profile in PROFILES:
            (destination / profile).mkdir()
    results = {}
    for profile in PROFILES:
        print('Measuring /MAP links', profile, flush=True)
        results[profile] = profile_costs(folder, profile, runs[profile], linker,
                                         text_ranges=text_ranges, diagnostics=destination)
    for profile, costs in results.items():
        _verify(folder, profile, runs[profile], linker)
        diag = destination / profile / 'link-costs'
        for name, record in costs.items():
            item = programs[name][profile]
            if any(record[k] != item[k] for k in ('exe_sha256', 'normalized_pe_sha256')):
                raise ValueError(f'Link replay differs from profile: {profile}/{name}')
            if (digest(diag / (name + '.log')) != record['log_sha256']
                    or digest(diag / (name + '.map.gz')) != record['map_gz_sha256']):
                raise ValueError(f'Changed link diagnostics: {profile}/{name}')
    check_files(folder / 'windows', programs, modes=PROFILES)
    if digest(folder / 'profiles.json') != checksum:
        raise ValueError('Changed profiles report during diagnostic links')
    schema = 'cgpui.studio.msvc-link-costs.v2' if text_ranges else 'cgpui.studio.msvc-link-costs.v1'
    report = dict(schema=schema, profiles_sha256=checksum, profiles=results,
                  scope='one diagnostic /MAP replay per output, link.exe only', release_accepted=False)
    save(destination / 'link-costs.json', report)
