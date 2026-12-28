"""Only compare like-for-like workspaces; this experiment cannot approve a release."""
from .studio_elf_inputs import PROGRAM

PROFILES = {'first': 'ship-linux', 'repeat': 'ship-linux', 'baseline': 'release'}
SAME = ('source_sha256', 'mcpp', 'triple', 'gcc', 'linker', 'specs', 'input_order_sha256',
        'objects', 'link_flags_sha256')


def common(runs, profiles=PROFILES):
    if runs.keys() != profiles.keys():
        raise ValueError('Incomplete Studio comparison')
    reference = runs['baseline']['build']
    tags = runs['baseline']['variants']['direct']['dynamic']
    for key, profile in profiles.items():
        row = runs[key]
        build = row['build']
        matched = 'direct' if profile == 'release' else 'gc'
        if (build['profile'] != profile or row['matched'] != matched
                or build['programs'][PROGRAM] != row['variants'][matched]['sha256']
                or any(build[name] != reference[name] for name in SAME)
                or any(build['compilation'][name] != reference['compilation'][name]
                       for name in ('common_sha256', 'unique_inputs'))):
            raise ValueError(f'Incompatible Studio build evidence: {key}')
        if any(variant['dynamic'] != tags for variant in row['variants'].values()):
            raise ValueError('Different ELF dependencies or search paths between builds')
    if len({row['build']['commands'] for row in runs.values()}) != len(profiles):
        raise ValueError('Expected distinct build workspaces')


def repeatable(first, repeat):
    for name in ('programs', 'compilation', 'app_objects_sha256'):
        if first['build'][name] != repeat['build'][name]:
            raise ValueError(f'Different ship-linux builds: {name}')
    if first['driver_sha256'] != repeat['driver_sha256']:
        raise ValueError('Different stripped Studio probes')
    for name, map_key in (('direct', 'before'), ('gc', 'after')):
        a, b = first['variants'][name], repeat['variants'][name]
        for field in ('sha256', 'build_id', 'bundle'):
            if a[field] != b[field]:
                raise ValueError(f'Non-reproducible Studio {name}: {field}')
        for field in ('attribution_sha256', 'text_bytes', 'fill_bytes'):
            if first['maps'][map_key][field] != repeat['maps'][map_key][field]:
                raise ValueError(f'Different Studio {name} map attribution: {field}')


def same_cases(runs, systems):
    reference = runs['first']['runtime']
    for key, trial in runs.items():
        run = trial['runtime']
        if (set(run['cases']) != set(systems) or run['initial_libraries'] != reference['initial_libraries']
                or (key != 'baseline' and (not run['stack'] or run['stack'] != reference['stack']))):
            raise ValueError('Inconsistent runtime environment or paint stack')
        for system in systems:
            case = run['cases'][system]
            if (case['device'] != reference['cases'][system]['device']
                    or case['first_frames'] != 4 or not case['injected_scenario']):
                raise ValueError('Incomplete or inconsistent native cases')


def compare(runs, systems):
    if runs.keys() != PROFILES.keys() or not systems:
        raise ValueError('Expected three builds and at least one window system')
    common(runs)
    repeatable(runs['first'], runs['repeat'])
    same_cases(runs, systems)
    release, candidate = (runs[name]['variants'] for name in ('baseline', 'first'))
    before = release['direct']['bytes']
    gc = release['gc']['bytes']
    ready = candidate['gc']['bundle']
    after = ready['runtime_bytes']
    return dict(release_bytes=before, release_gc_bytes=gc, release_gc_saving=before - gc,
                ship_gc_with_debug_bytes=candidate['gc']['bytes'], ship_gc_runtime_bytes=after,
                ship_direct_runtime_bytes=candidate['direct']['bundle']['runtime_bytes'],
                runtime_saving=before - after, runtime_percent_saved=round(100 * (before - after) / before, 2),
                runtime_zip_bytes=ready['runtime']['zip_bytes'], debug_bytes=ready['symbols_bytes'],
                symbols_zip_bytes=ready['symbols']['zip_bytes'], provider_bytes=ready['external_bytes'],
                fixture_bytes=ready['document_bytes'], with_provider_bytes=ready['with_provider_bytes'],
                with_fixture_bytes=ready['with_fixture_bytes'], reproducible_ship_builds=2,
                first_frame_launches=4 * len(systems) * len(runs), injected_scenarios=len(systems) * len(runs))
