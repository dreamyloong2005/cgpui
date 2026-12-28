"""Read only bounded local failed-run metadata; no script evaluation, image import or child launch."""
from hashlib import sha256
import json
import re

import preview_bar_case
import preview_rollback_case
import preview_slider_case
from preview_client import STATUS
from preview_pixel_history import check_pixels
from preview_rollback_history import check_history

LIMIT = 64 * 1024
FAILURES = (STATUS - {'ok'}) | set(
    'pixel-mismatch unconfirmed-dispatch stale-frame reload-not-confirmed unexpected-tree wrong-revision '
    'slider-state layout viewport deadline invalid-receipt session-error'.split())


def _fill(text):
    if not isinstance(text, str) or not re.fullmatch('[0-9a-fA-F]{6}', text):
        raise ValueError
    return text.upper()


def _unique(items):
    data = dict(items)
    if len(data) != len(items):
        raise ValueError
    return data


def _check_group(group, steps):
    # Exclude bool-as-number substitutions and malformed/missing baseline dimensions.
    device = group['device']
    if (device.keys() != {'adapter_sha256', 'software'} or type(device['software']) is not bool
            or not re.fullmatch('[a-f0-9]{64}', device['adapter_sha256'])
            or not group.keys() <= {'a', 'b', 'device', 'a_image', 'b_image'}):
        raise ValueError
    for key in ('a', 'b'):
        if key in group:
            window = group[key]
            if (window.keys() != {'viewport', 'dpi'} or window['viewport'] != [400, 240]
                    or type(window['dpi']) is not float or not 0 < window['dpi'] <= 16):
                raise ValueError
        if key + '_image' in group:
            image = group[key + '_image']
            width, height = image['size']
            if (key not in group or image.keys() != {'size', 'encoding'} or image['encoding'] not in ('linear', 'srgb')
                    or type(width) is not int or type(height) is not int or min(width, height) <= 0
                    or width * height > 4194304):
                raise ValueError
    if not isinstance(steps, list) or not 1 <= len(steps) <= 22 or steps[0]['status'] != 'ok':
        raise ValueError
    for step in steps:
        if not isinstance(step, dict):
            raise ValueError
        if 'tree' in step:
            tree, name = step['tree'], step['window']
            if (name not in ('a', 'b') or type(tree['dpi']) is not float
                    or group[name] != dict(dpi=tree['dpi'], viewport=tree['viewport'])):
                raise ValueError


def prepare(runs, args):
    rollback = args.check_rollback is not None or args.retry_rollback is not None
    slider = args.check_slider is not None or args.retry_slider is not None
    if rollback:
        recipe, run_id, value = preview_rollback_case.recipe, args.retry_rollback, args.check_rollback
    elif slider:
        recipe, run_id, value = preview_slider_case.recipe, args.retry_slider, args.check_slider
    else:
        recipe, run_id, value = preview_bar_case.recipe, args.retry_bar, args.check_bar
    if run_id is None:
        return recipe(args.system, args.backend, value if rollback else _fill(value)), None
    suffix = f'-session-{args.system}-{args.backend}'
    if not re.fullmatch(r'[0-9]{8}T[0-9]{6}\.[0-9]{6}Z' + re.escape(suffix), run_id):
        raise ValueError
    try:
        path = runs / run_id / 'report.json'
        if path.resolve(strict=True) != runs.resolve(strict=True) / run_id / 'report.json' or not path.is_file():
            raise ValueError
        with path.open('rb') as stream:
            raw = stream.read(LIMIT + 1)
        if len(raw) > LIMIT:
            raise ValueError
        old = json.loads(raw.decode('utf-8'), object_pairs_hook=_unique)
        value = old['recipe']['expected_step'] if rollback else _fill(old['recipe']['expected_fill'])
        case = recipe(args.system, args.backend, value)
        if (old['protocol'] != 'CG1' or old['run_id'] != run_id or old['outcome'] != 'failed'
                or old['retry_of'] is not None or old['recipe'] != case or type(old['recipe']['seed']) is not int
                or not re.fullmatch('[a-f0-9]{64}', old['build']['sha256'])):
            raise ValueError
        _check_group(old['group'], old['steps'])
        if rollback:
            check_history(old, FAILURES)
        else:
            if old['failure'] not in FAILURES or old['output'] != 'renderer-readback':
                raise ValueError
            check_pixels(old['group'], old['steps'], old['failure'], case)
        return case, dict(run_id=run_id, digest=sha256(raw).hexdigest(), group=old['group'],
                          failure=old['failure'], binary=old['build']['sha256'])
    except (KeyError, TypeError, AttributeError, ValueError, RuntimeError, OSError):
        raise ValueError('Invalid first run') from None
