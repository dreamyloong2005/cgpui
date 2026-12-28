"""Match the interactive binary's opening and closing device records to one capture."""
from hashlib import sha256
import re


def read_native(path, group):
    with path.open('rb') as stream:
        raw = stream.read(4097)
    if len(raw) > 4096 or sha256(raw).hexdigest() != group['sha256']['native']:
        raise ValueError('Native receipt size or digest mismatch')
    lines = raw.decode('utf8').replace('\r\n', '\n').split('\n')
    if len(lines) != 3 or lines[-1]:
        raise ValueError('Expected one complete native run')
    scale = None
    if not re.fullmatch('[A-Za-z0-9_-]{1,64}', group['clock_id']):
        raise ValueError('Expected a single ASCII capture identifier')
    for line, stage in zip(lines[:2], ('begin', 'end'), strict=True):
        fields = line.split('\t')
        if (len(fields) != 10 or fields[:6] != ['progress-optical-v1', stage, group['clock_id'],
                group['system'], group['backend'], '0'] or fields[8:] != ['physical=unverified', group['adapter']]
                or not re.fullmatch('[1-9][0-9]{0,5}', fields[6])
                or not re.fullmatch('[1-9][0-9]{0,18}', fields[7])):
            raise ValueError('Native device does not match declared capture group')
        current, frames = int(fields[6]), int(fields[7])
        # Session::observe accepts scales in [0.1, 32]; FrameStatistics uses a signed int.
        # A plausible rounded bar size alone cannot establish either bound.
        if not 100 <= current <= 32000 or frames > 2**31 - 1:
            raise ValueError('Scale or frame counter exceeds native session limits')
        if (stage == 'begin' and frames != 1) or (scale is not None and scale != current):
            raise ValueError('Inconsistent native scale or frame counter')
        scale = current
    width, height = group['bar_px'][2:]
    if abs(width * 10 - scale) > 10 or abs(height * 50 - scale) > 50:
        raise ValueError('Physical bar size does not match native scale')
    return dict(frames=frames, scale_milli=scale)
