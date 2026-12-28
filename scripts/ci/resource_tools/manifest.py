"""B3 schema 1. Validate all declarations before reading resource bytes."""
from collections import Counter
import re

from .files import check_layout, input_root, measure, validate_path
from .shaders import shader_format, shader_reader


TARGETS = {'windows': ('dx12', 'vulkan'), 'linux': ('vulkan',), 'macos': ('metal',)}
LOADS = ('bundled', 'external', 'on-demand', 'document')
REQUIRED = {'path', 'component', 'platform', 'backend', 'required', 'license', 'redistributable', 'load'}
OPTIONAL = {'source', 'fallback', 'size', 'sha256'}


def declaration(row, platform, backend, inventory):
    if not isinstance(row, dict):
        raise ValueError('Expected a resource object')
    if fields := (REQUIRED - row.keys()) | (row.keys() - REQUIRED - OPTIONAL):
        raise ValueError(f'{row.get("path")!r}: missing or unknown fields: {sorted(fields)}')
    path = row['path']
    validate_path(path)
    validate_path(row.get('source', path))
    shader_format(row)
    for field in ('required', 'redistributable'):
        if type(row[field]) is not bool:
            raise ValueError(f'{path}: expected boolean {field}')
    for field in ('component', 'license', 'fallback'):
        if field == 'fallback' and field not in row and row['required'] and row['load'] == 'bundled':
            continue
        value = row.get(field)
        if not isinstance(value, str) or not value.strip() or not value.isprintable():
            raise ValueError(f'{path}: expected nonempty {field}')
    if not inventory and not row['redistributable']:
        raise ValueError(f'{path}: redistribution not authorized')
    if row['platform'] not in (platform, 'any') or row['backend'] not in (backend, 'any'):
        raise ValueError(f'{path}: resource does not match {platform}/{backend}')
    if row['load'] not in LOADS:
        raise ValueError(f'{path}: unknown load method')
    if 'size' in row or 'sha256' in row:
        if (type(row.get('size')) is not int or row['size'] < 0
                or not isinstance(row.get('sha256'), str) or not re.fullmatch('[0-9a-f]{64}', row['sha256'])):
            raise ValueError(f'{path}: expected size and lower-case SHA-256 together')


def record(root, row, backend):
    # The source is an input location, not a runtime path. Do not publish it.
    entry = {k: row[k] for k in sorted(REQUIRED | {'fallback'}) if k in row}
    actual = measure(root, row.get('source', row['path']), reader=shader_reader(row, backend))
    pin = dict(size=row['size'], sha256=row['sha256']) if 'size' in row else None
    if actual is None:
        if row['required']:
            raise ValueError(f'Missing required resource: {row["path"]}')
        entry.update(status='missing-optional', size=None, sha256=None)
        if pin:
            entry['expected'] = pin
    else:
        if pin and actual != pin:
            raise ValueError(f'Size or SHA-256 mismatch: {row["path"]}')
        entry.update(status='present', **actual)
    return entry


def totals(entries):
    by_component = Counter()
    by_load = dict.fromkeys(LOADS, 0)
    distinct = {}
    missing = expected = unknown = 0
    for row in entries:
        if row['status'] == 'missing-optional':
            missing += 1
            if 'expected' in row:
                expected += row['expected']['size']
            else:
                unknown += 1
            continue
        by_component[row['component']] += row['size']
        by_load[row['load']] += row['size']
        distinct[row['sha256']] = row['size']
    present = sum(by_load.values())
    return dict(declared=len(entries), present=len(entries) - missing, missing_optional=missing,
                present_bytes=present, distinct_present_bytes=sum(distinct.values()),
                bundled_bytes=by_load['bundled'], complete_bytes=None if unknown else present + expected,
                present_bytes_by_load=by_load, present_bytes_by_component=dict(by_component))


def make_manifest(spec, root, platform, backend, *, inventory=False):
    if type(inventory) is not bool:
        raise ValueError('Expected boolean inventory mode')
    if (not isinstance(spec, dict) or spec.keys() != {'schema', 'resources'}
            or type(spec['schema']) is not int or spec['schema'] != 1
            or not isinstance(spec['resources'], list)):
        raise ValueError('Expected schema 1 and a resources array')
    if backend not in TARGETS.get(platform, ()):
        raise ValueError(f'Unsupported target: {platform}/{backend}')
    root = input_root(root)
    rows = spec['resources']
    for row in rows:
        declaration(row, platform, backend, inventory)
    check_layout(row['path'] for row in rows)
    entries = [record(root, row, backend) for row in sorted(rows, key=lambda r: r['path'])]
    return dict(schema=1, kind='cgpui.resource-manifest', mode='inventory' if inventory else 'package',
                platform=platform, backend=backend, resources=entries, totals=totals(entries))
