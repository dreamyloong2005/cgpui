"""B4 review thresholds for the fixed five-consumer set."""
from collections import Counter

from .consumers import CONSUMERS
from .lab_evidence import changes as link_changes, validate as validate_links


def strings(value):
    return isinstance(value, list) and value and all(isinstance(s, str) and s for s in value)


def configuration(report):
    if type(report.get('schema')) is not int or report['schema'] not in (1, 2):
        raise ValueError('Expected schema 1 or 2')
    if not isinstance(report.get('run_id'), str) or not report['run_id']:
        raise ValueError('Missing run_id')
    if not isinstance(report['consumers'], dict) or set(report['consumers']) != set(CONSUMERS):
        raise ValueError('Expected the complete Component Lab consumer set')
    build, package = report['build'], report['package']
    for group, keys in ((build, ('triple', 'fingerprint', 'compiler', 'compiler_version', 'mcpp')),
                        (package, ('format', 'method', 'contents', 'zlib'))):
        for key in keys:
            if not isinstance(group.get(key), str) or not group[key]:
                raise ValueError(f'Missing {key}')
    if (build.get('profile') != 'release' or not strings(build.get('packages'))
            or not strings(build.get('lab_main_flags')) or package['format'] != 'zip'):
        raise ValueError('Expected Release packages, compiler flags and ZIP settings')
    if report['schema'] == 2:
        validate_links(report)
    elif 'links' in report or 'policy' in report:
        raise ValueError('Schema 1 cannot carry schema 2 evidence')
    return {'build': build, 'package': package}


def byte_count(record, key, minimum=0):
    value = record[key]
    if type(value) is not int or value < minimum:
        raise ValueError(f'Invalid {key}')
    return value


def pe_parts(row):
    pe = row['pe']
    if not strings(pe['direct_imports']) or not pe['sections']:
        raise ValueError('Incomplete PE metadata')
    sections = Counter()
    for section in pe['sections']:
        name = section['name']
        if not isinstance(name, str) or not name:
            raise ValueError('Invalid PE section name')
        sections[name] += byte_count(section, 'file_bytes')
    other = byte_count(pe, 'other_file_bytes')
    if sum(sections.values()) + other != row['exe_bytes']:
        raise ValueError('PE section file bytes do not match the executable')
    return sections, other, set(pe['direct_imports'])


def pe_diff(old, new):
    before, overhead, imports = pe_parts(old)
    after, current, active = pe_parts(new)
    changed = {k: after[k] - before[k] for k in sorted(before.keys() | after.keys())
               if after[k] != before[k]}
    return dict(section_delta_bytes=changed, other_delta_bytes=current - overhead,
                added_imports=sorted(active - imports), removed_imports=sorted(imports - active))


def consumer_diff(old, new, windows):
    result = {'over_budget': []}
    for key in ('exe_bytes', 'staged_bytes', 'zip_bytes'):
        before = byte_count(old, key, 1)
        after = byte_count(new, key, 1)
        delta = after - before
        result[key] = dict(baseline=before, candidate=after, delta=delta)
        if key != 'zip_bytes':
            # An integer delta exceeds 2% iff it exceeds floor(baseline / 50).
            limit = max(64 * 1024, before // 50)
            result[key]['limit'] = limit
            if delta > limit:
                result['over_budget'].append(key)
    if windows:
        result['pe'] = pe_diff(old, new)
    return result


def compare(baseline, candidate):
    try:
        first, second = configuration(baseline), configuration(candidate)
        if baseline['schema'] != candidate['schema']:
            raise ValueError('Different report schemas')
        for section in first:
            for key in sorted(first[section].keys() | second[section].keys()):
                if (key not in first[section] or key not in second[section]
                        or first[section][key] != second[section][key]):
                    raise ValueError(f'Different {section}.{key}')
        windows = 'windows' in first['build']['triple']
        rows = {name: consumer_diff(baseline['consumers'][name], candidate['consumers'][name],
                                    windows) for name in CONSUMERS}
        if baseline['schema'] == 2:
            for name, row in rows.items():
                row.update(link_changes(baseline['links'], candidate['links'], name))
    except (AttributeError, KeyError, TypeError) as exc:
        raise ValueError(f'Invalid or incomplete report: {exc}') from exc
    review = [name for name, row in rows.items() if row['over_budget']
              or (baseline['schema'] == 2 and row['pe']['added_imports'])]
    return dict(schema=baseline['schema'], baseline=baseline['run_id'], candidate=candidate['run_id'],
                review=review, consumers=rows)
