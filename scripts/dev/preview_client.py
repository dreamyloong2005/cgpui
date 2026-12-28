"""CG1 Progress client. All handles, grants and request numbers belong to one child."""
from dataclasses import dataclass
import math
import re
from threading import Lock

from preview_controls import CONTROL_KEYS, control_fields
from preview_identity import window_identity

STATUS = frozenset('ok format stale replay argument version target operation outside missing miss timeout '
                   'action denied unhandled rejected unsupported busy limit readback device schema'.split())


@dataclass(frozen=True)
class Receipt:
    number: int
    status: str
    fields: dict
    pixels: bytes


def positive(text):
    if not re.fullmatch('[1-9][0-9]{0,19}', text) or int(text) >= 2**64:
        raise ValueError('Invalid positive integer')
    return int(text)


def coordinates(text, count):
    try:
        values = tuple(map(float, text.split(',')))
    except ValueError:
        raise ValueError('Invalid geometry') from None
    if len(values) != count or not all(map(math.isfinite, values)):
        raise ValueError('Invalid geometry')
    return values


def validate_frame(data, capture, pixels, *, action=False):
    keys = {'frame', 'revision', 'viewport', 'dpi', 'percent', 'focused', 'root', 'demo/bar'}
    keys.update(control_fields(data, capture, action))
    if action and 'dispatch' in data:
        positive(data['dispatch'])
        keys.add('dispatch')
    if capture:
        keys.update(('width', 'height', 'encoding'))
    if keys != data.keys() or data['root'] != '0' or data['focused'] not in ('0', '1'):
        raise ValueError('Unexpected exported fields')
    positive(data['frame'])
    if data['revision'] != '0':
        positive(data['revision'])
    if (not data['percent'].isdecimal() or int(data['percent']) > 100 or not 0 < coordinates(data['dpi'], 1)[0] <= 16
            or min(coordinates(data['viewport'], 2)) <= 0):
        raise ValueError('Unexpected Progress state')
    for key in keys:
        if key.startswith('demo/') and min(coordinates(data[key], 4)[2:]) <= 0:
            raise ValueError('Invalid node bounds')
    if capture and (data['encoding'] not in ('srgb', 'linear') or
                    len(pixels) != 4 * positive(data['width']) * positive(data['height'])):
        raise ValueError('Invalid RGBA8 readback')


def decode(header, payload, number, target, verb, granted):
    parts = header.split(' ')
    if (len(parts) < 6 or parts[:4] != ['CG1', str(number), *map(str, target)]
            or parts[-1] != str(len(payload)) or parts[4] not in STATUS):
        raise ValueError('Uncorrelated preview response')
    status, fields = parts[4], {}
    for token in parts[5:-1]:
        key, _, value = token.partition('=')
        if key in fields or not key or not value or not value.isprintable():
            raise ValueError('Invalid response fields')
        fields[key] = value
    capture = verb == 'capture' and status == 'ok'
    if (capture and not granted) or (payload and not capture):
        raise ValueError('Unexpected image')
    if status == 'ok':
        if verb in ('tree', 'act', 'wait', 'capture'):
            validate_frame(fields, capture, payload, action=verb == 'act')
        elif verb == 'pick' and fields.keys() == {'hit', 'frame'} and fields['hit'] in CONTROL_KEYS:
            positive(fields['frame'])
        elif verb == 'reload' and fields.keys() == {'revision', 'frame', 'other'}:
            for key, value in fields.items():
                if (key, value) != ('revision', '0'):
                    positive(value)
        elif verb != 'windows' and (verb != 'handoff' or fields):
            raise ValueError('Unexpected operation result')
    elif status == 'rejected':
        if verb != 'reload' or fields.keys() != {'revision', 'line', 'column'}:
            raise ValueError('Invalid rejection')
        for value in fields.values():
            if value != '0':
                positive(value)
    elif fields:
        raise ValueError('Unexpected error payload')
    return Receipt(number, status, fields, payload)


class Client:
    def __init__(self, child, system, backend, capture=False, *, seed=None):
        self.child, self.system, self.backend = child, system, backend
        self.capture = capture
        self.number = 0
        self._lock = Lock()
        self.targets = {}
        self.device = None
        self._restore_prefix = None if seed is None else seed[:3]
        self.handshake = self.call('windows', argument='' if seed is None else 'restore ' + seed, timeout_ms=10000)
        if self.handshake.status != 'ok':
            raise RuntimeError('Preview startup failed: ' + self.handshake.status)

    def _windows(self, data):
        schema, device = window_identity(data, self.system, self.backend, self.capture, self._restore_prefix)
        targets = {}
        for alias in ('a', 'b'):
            window, generation, _ = map(positive, data[alias].split(','))
            targets[alias] = (window, generation)
        if targets['a'][0] == targets['b'][0] or (self.targets and self.targets != targets):
            raise ValueError('Unexpected window replacement')
        if self.device and device != self.device:
            raise ValueError('Unexpected adapter change')
        self.schema = schema
        self.device = device
        self.targets = targets

    def call(self, verb, alias='a', argument='', timeout_ms=3000, *, target=None):
        if not self._lock.acquire(blocking=False):
            raise RuntimeError('Preview request already in flight')
        try:
            return self._call(verb, alias, argument, timeout_ms, target)
        finally:
            self._lock.release()

    def _call(self, verb, alias, argument, timeout_ms, target):
        if not re.fullmatch('[a-z]+', verb) or type(timeout_ms) is not int or not 1 <= timeout_ms <= 10000:
            raise ValueError('Invalid command')
        if target is None:
            target = (0, 0) if verb == 'windows' else self.targets[alias]
        self.number += 1
        line = f'CG1 {self.number} {timeout_ms} {target[0]} {target[1]} {verb}'
        if argument:
            line += ' ' + argument
        reply = self.child.exchange(line, timeout=timeout_ms / 1000 + 3)
        result = decode(*reply, self.number, target, verb, self.capture)
        if verb == 'act' and result.status == 'ok' and argument.endswith(' trace') != ('dispatch' in result.fields):
            raise ValueError('Unexpected dispatch evidence')
        if verb == 'windows' and result.status == 'ok':
            self._windows(result.fields)
        return result
