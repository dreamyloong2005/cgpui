"""Pure validation and deltas for Component Lab schema 2, not a linker or a build."""
import re

from . import lab_policy as lab
from .consumers import CONSUMERS
from .image_codec_links import check_codec_layout
from .studio_links import SYSTEM_LIBS


def digest(text):
    if not isinstance(text, str) or not re.fullmatch('[0-9a-f]{64}', text):
        raise ValueError('Expected a SHA-256 digest')


def counts(values, allowed=None):
    if not isinstance(values, dict) or (allowed is not None and values.keys() - allowed):
        raise ValueError('Unexpected owner in counts')
    for name, n in values.items():
        if not isinstance(name, str) or not name or type(n) is not int or n <= 0:
            raise ValueError('Expected positive integer counts')
    return sum(values.values())


def validate_map(name, entry, owners):
    if entry['filename'] != name + '.map':
        raise ValueError(f'Unexpected map name for {name}')
    digest(entry['map_sha256'])
    digest(entry['normalized_pe_sha256'])
    symbols = entry['symbols']
    total = symbols['function_rows']
    distinct = symbols['distinct_function_addresses']
    other = symbols['other_function_rows']
    if (any(type(x) is not int for x in (total, distinct, other))
            or not 0 < distinct <= total or other < 0
            or counts(symbols['function_rows_by_owner'], owners.keys())
            + counts(symbols['ambiguous_object_rows']) + other != total):
        raise ValueError(f'Invalid map function counts for {name}')
    if lab.PACKAGES[name] == 'component-lab':
        examples = symbols['example_object_rows']
        for stem, scene in (('button_scene', 'lab_button'), ('progress', 'component_lab'),
                            ('effect_file', 'lab_effect')):
            n = examples.get('cgpui_component-lab/' + stem + '.obj')
            if type(n) is not int or n < 0 or (n > 0) != (name == scene):
                raise ValueError(f'Unexpected retained functions from {stem}.obj for {name}')


def validate(report):
    build, links, rows = report['build'], report['links'], report['consumers']
    if (build['triple'] != lab.TRIPLE or report['policy'] != lab.policy()
            or build['lab_main_flags'] != ['/std:c++latest', '/MT', '/O2', '/DNDEBUG']
            or build['packages'] != list(lab.MEMBERS)):
        raise ValueError('Unsupported Component Lab build or feature policy')
    digest(links['graph_sha256'])
    maps = links['maps']
    if (not isinstance(maps, dict) or (maps and maps.keys() != rows.keys())
            or any(links[k].keys() != rows.keys() for k in ('owners', 'libraries'))):
        raise ValueError('Incomplete Component Lab link evidence')
    lab.check_imports(rows)
    codec = check_codec_layout(links['owners'])
    for name in CONSUMERS:
        row, owners = rows[name], links['owners'][name]
        digest(row['exe_sha256'])
        digest(row['zip_sha256'])
        imports = row['pe']['direct_imports']
        if not imports or imports != sorted({lib.lower() for lib in imports}):
            raise ValueError(f'Expected unique, sorted lowercase imports for {name}')
        if row['staged_bytes'] != row['exe_bytes']:
            raise ValueError(f'Expected executable-only staging for {name}')
        if (owners.keys() != lab.expected_owners(name) | codec or not counts(owners)
                or links['libraries'][name] != sorted(lib + '.lib' for lib in SYSTEM_LIBS)):
            raise ValueError(f'Unexpected link inputs for {name}')
        if maps:
            validate_map(name, maps[name], owners)


def delta(old, new):
    return {k: new.get(k, 0) - old.get(k, 0) for k in sorted(new.keys() | old.keys())
            if new.get(k) != old.get(k)}


def changes(before, after, name):
    result = dict(object_delta=delta(before['owners'][name], after['owners'][name]))
    if bool(before['maps']) != bool(after['maps']):
        raise ValueError('Both reports must use the same map collection mode')
    if before['maps']:
        a, b = (group['maps'][name] for group in (before, after))
        result.update(function_row_delta=delta(a['symbols']['function_rows_by_owner'],
                                               b['symbols']['function_rows_by_owner']),
                      same_normalized_pe=a['normalized_pe_sha256'] == b['normalized_pe_sha256'])
    return result
