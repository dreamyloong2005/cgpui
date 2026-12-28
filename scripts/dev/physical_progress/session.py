"""One declared device, physical region, timebase and immutable set of evidence files."""
from hashlib import file_digest, sha256
import json
import re

BACKENDS = {'win32': ('dx12', 'vulkan'), 'x11': ('vulkan',), 'wayland': ('vulkan',), 'cocoa': ('metal',)}
SHARED = {'source', 'instrument', 'clock_id'}
ARTIFACTS = ('build', 'capture', 'trace', 'calibration', 'native')


def _unique(pairs):
    result = dict(pairs)
    if len(result) != len(pairs):
        raise ValueError('Duplicate metadata field')
    return result


def _document(path, keys):
    with path.open('rb') as stream:
        raw = stream.read(1_048_577)
    if len(raw) > 1_048_576:
        raise ValueError('Oversize session or calibration')
    try:
        record = json.loads(raw.decode('utf8'), object_pairs_hook=_unique)
    except RecursionError as exc:
        raise ValueError('Unexpected nested metadata') from exc
    if (not isinstance(record, dict) or set(record) != keys | SHARED | {'schema'}
            or type(record['schema']) is not int or record['schema'] != 1):
        raise ValueError(f'Unexpected fields or version: {path.name}')
    return record, sha256(raw).hexdigest()


def _labels(record, fields):
    for name in fields:
        text = record[name]
        if (not isinstance(text, str) or not text.isprintable() or text != text.strip()
                or not 1 <= len(text) <= 160):
            raise ValueError(f'Missing or invalid label: {name}')


def _pixels(record, key, count):
    values = record[key]
    if (not isinstance(values, list) or len(values) != count
            or any(type(v) is not int or not 0 <= v <= 131072 for v in values)):
        raise ValueError(f'Invalid physical pixel coordinates: {key}')
    return values


def _mapping(record):
    width, height = _pixels(record, 'panel_px', 2)
    x, y, w, h = _pixels(record, 'bar_px', 4)
    sx, sy = _pixels(record, 'sample_px', 2)
    # The reference rectangle is 100 x 20 logical pixels. Allow edge rounding,
    # not a different aspect ratio or an unrelated location on the desktop.
    if (w < 10 or h < 2 or abs(w - 5 * h) > 5 or x + w > width or y + h > height
            or not x <= sx < x + w or not y <= sy < y + h
            or abs(5 * (sx - x) - 3 * w) > 5 or abs(2 * (sy - y) - h) > 2):
        raise ValueError('Sample does not map to bar-local (60,10) on the specified panel')


def _actions(actions):
    if not isinstance(actions, list) or not 1 <= len(actions) <= 10000:
        raise ValueError('Expected the ordered list of all attempted actions')
    for action in actions:
        if (not isinstance(action, dict) or set(action) != {'focused', 'before', 'after'}
                or type(action['focused']) not in (bool, type(None))):
            raise ValueError('Invalid action annotation')
        for value in (action['before'], action['after']):
            if value is not None and (type(value) is not int or not 0 <= value <= 100):
                raise ValueError('Expected a percentage or null')


def load_session(session_path, calibration_path):
    labels = SHARED | {'system', 'backend', 'adapter', 'driver', 'panel', 'keyboard'}
    session, digest = _document(session_path, labels | {
        'sha256', 'input', 'software', 'refresh_millihz', 'panel_px', 'bar_px', 'sample_px',
        'window_ticks', 'actions'})
    _labels(session, labels)
    if (session['input'] != 'physical_right_arrow' or session['software'] is not False
            or session['source'] not in ('high_speed_camera', 'synchronized_sensor')
            or session['backend'] not in BACKENDS.get(session['system'], ())):
        raise ValueError('Expected physical input and a hardware backend on the declared platform')
    for name in ('window_ticks', 'refresh_millihz'):
        if type(session[name]) is not int or not 1 <= session[name] <= 10_000_000:
            raise ValueError(f'Invalid {name}')
    _mapping(session)
    _actions(session['actions'])
    hashes = session['sha256']
    if (not isinstance(hashes, dict) or set(hashes) != set(ARTIFACTS)
            or any(not isinstance(h, str) or not re.fullmatch('[0-9a-f]{64}', h) for h in hashes.values())
            or len(set(hashes.values())) != len(ARTIFACTS)):
        raise ValueError('Expected distinct SHA-256 digests for build, capture, calibration, native and trace')
    calibration, actual = _document(calibration_path, {
        'method', 'reference', 'sample_hz', 'clock_error_ppm', 'skew_us'})
    _labels(calibration, {'method', 'reference'})
    if actual != hashes['calibration'] or any(session[k] != calibration[k] for k in SHARED):
        raise ValueError('Calibration digest, instrument, acquisition mode or clock mismatch')
    return session, calibration, digest


def verify_file(path, expected):
    if not path.is_file() or not path.stat().st_size:
        raise ValueError(f'Expected a nonempty file: {path.name}')
    with path.open('rb') as stream:
        if file_digest(stream, 'sha256').hexdigest() != expected:
            raise ValueError(f'Artifact digest mismatch: {path.name}')
