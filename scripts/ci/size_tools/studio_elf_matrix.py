"""Compare only the measured mcpp output of each optimization, never mix unmatched variants."""
from .studio_elf_compare import common
from .studio_elf_inputs import DRIVER, PROGRAM
from .studio_elf_profiles import MATRIX


def programs(directory, runs, systems):
    common(runs, MATRIX)
    baseline = runs['baseline']['runtime']
    apps, drivers = {}, {}
    if not systems or len(set(systems)) != len(systems):
        raise ValueError('Expected distinct window systems')
    external = runs['o2']['variants']['gc']['bundle']['resources']
    for name, profile in MATRIX.items():
        stage = runs[name]
        matched = stage['matched']
        if set(stage['variants']) != {matched}:
            raise ValueError('Unexpected Studio matrix variants')
        raw, runtime = stage['variants'][matched], stage['runtime']
        if (set(runtime['cases']) != set(systems) or not runtime['initial_libraries']
                or runtime['initial_libraries'] != baseline['initial_libraries']):
            raise ValueError('Inconsistent Studio window systems or dependencies')
        for system, case in runtime['cases'].items():
            if (case['device'] != baseline['cases'][system]['device']
                    or case['first_frames'] != 2 or not case['injected_scenario']):
                raise ValueError('Invalid native Studio control')
        root = directory / name / matched
        if profile == 'release':
            apps[name] = root / PROGRAM, raw['sha256']
        else:
            bundle = raw['bundle']
            if (not runtime['stack'] or runtime['stack_system'] != systems[-1]
                    or bundle['resources'] != external or bundle['build_id'] != raw['build_id']):
                raise ValueError('Incomplete symbols or changed resources')
            apps[name] = root / 'unpacked' / PROGRAM, bundle['runtime']['sha256']
        drivers[name] = directory / name / DRIVER, stage['driver_sha256']
    return apps, drivers


def sizes(runs):
    """Report costs relative to the unstripped control and a like-for-like stripped candidate."""
    rows = {}
    provider = runs['o2']['variants']['gc']['bundle']['external_bytes']
    for name, profile in MATRIX.items():
        stage = runs[name]
        row = stage['variants'][stage['matched']]
        if profile == 'release':
            size, compressed, debug = row['bytes'], row['exe_zip_bytes'], None
        else:
            bundle = row['bundle']
            size, compressed, debug = bundle['runtime_bytes'], bundle['runtime']['zip_bytes'], bundle['symbols_bytes']
        before = rows['baseline']['runtime_bytes'] if rows else size
        reference = 'os' if name == 'os-lto' else 'o2' if name in ('os', 'oz') else 'baseline'
        prev = rows[reference]['runtime_bytes'] if rows else size
        rows[name] = dict(profile=profile, runtime_bytes=size, runtime_zip_bytes=compressed, symbol_bytes=debug,
                          with_provider_bytes=size + provider, text_bytes=stage['maps']['text_bytes'],
                          saving_vs_release_pct=round(100 * (before - size) / before, 3),
                          step_reference=reference, step_saved_bytes=prev - size,
                          step_saved_pct=round(100 * (prev - size) / prev, 3))
    return rows
