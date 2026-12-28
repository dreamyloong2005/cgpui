"""Read labeled ticks in capture order. Never sort, fill gaps or silently lose attempts."""
from hashlib import sha256
import re

from .edges import analyze

ROW = re.compile(rb'([1-9][0-9]{0,4}),(0|[1-9][0-9]{0,18}),(up|down|unknown),(blue|green|unknown)\r?\n')
MAX_SAMPLES = 250_000


def _action(number, samples, annotation, window):
    result = analyze(samples, window_ticks=window)
    details = dict(trial=number, annotation=annotation, samples=len(samples))
    if not samples:
        return dict(**details, status='dropped', reason='missing_trial')
    details.update(first_tick=samples[0][0], last_tick=samples[-1][0])
    # A correct optical edge is insufficient if the UI action itself was not verified.
    if annotation['focused'] is not True or annotation['before'] != 25:
        return dict(**details, status='dropped', reason='unverified_start', optical=result)
    if result['status'] == 'observed' and annotation['after'] is None:
        return dict(**details, status='dropped', reason='unreadable_result', optical=result)
    # A known wrong result after a confirmed press survives a truncated optical tail.
    if 'key_tick' in result and result['status'] != 'failed' and annotation['after'] not in (75, None):
        return dict(**details, status='failed', reason='wrong_value', optical=result)
    return {**details, **result}


def read_trace(path, session):
    actions, window = session['actions'], session['window_ticks']
    if window > MAX_SAMPLES - 4:
        raise ValueError('Observation window exceeds per-trial sample budget')
    digest = sha256()
    observations, samples = [], []
    current, last = 1, -1
    with path.open('rb') as stream:
        header = stream.readline(64)
        if header not in (b'trial,tick,key,bar\n', b'trial,tick,key,bar\r\n'):
            raise ValueError('Expected trial,tick,key,bar header')
        digest.update(header)
        while line := stream.readline(64):
            match = ROW.fullmatch(line)
            if not match:
                raise ValueError('Invalid or truncated optical sample')
            digest.update(line)
            trial, tick = int(match[1]), int(match[2])
            if not current <= trial <= len(actions) or tick <= last:
                raise ValueError('Out-of-order trial, reused ticks or unlisted attempt')
            while current < trial:
                observations.append(_action(current, samples, actions[current - 1], window))
                current += 1
                samples = []
            if len(samples) >= MAX_SAMPLES:
                raise ValueError('Too many samples in one action')
            samples.append((tick, match[3].decode('ascii'), match[4].decode('ascii')))
            last = tick
    if digest.hexdigest() != session['sha256']['trace']:
        raise ValueError('Trace digest mismatch')
    while current <= len(actions):
        observations.append(_action(current, samples, actions[current - 1], window))
        current += 1
        samples = []
    return observations
