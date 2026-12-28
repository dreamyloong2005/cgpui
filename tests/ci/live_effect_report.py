"""Require both windows to agree on real surfaces, frames, rollback and pixel evidence."""
import json
import re
import struct
import zlib

BACKENDS = {'win32': ('dx12', 'vulkan'), 'x11': ('vulkan',), 'wayland': ('vulkan',), 'cocoa': ('metal',)}
STEP = re.compile(r'step (\d+) revision=(\d+) frame=([1-9]\d*) other_frame=([1-9]\d*) '
                  r'system=(x11|wayland|win32|cocoa) pixels=ok attribution=ok trace=(ok|off) software=([01]) (.+)')


def audit(steps, system, measure=False):
    revisions = (1, 1, 2, 3, 3, 5)
    if len(steps) != len(revisions):
        raise ValueError('Expected all six native shader checkpoints')
    device = None
    a = b = 0
    for index, line in enumerate(steps):
        match = STEP.fullmatch(line)
        if (not match or int(match[1]) != index or int(match[2]) != revisions[index]
                or match[5] != system or int(match[3]) <= a or int(match[4]) <= b):
            raise ValueError(f'Invalid, stale or mixed shader evidence at step {index}')
        if match[6] != ('off' if measure else 'ok'):
            raise ValueError('Unexpected timeline mode')
        current = dict(system=system, software=match[7] == '1', adapter=match[8], physical='unverified',
                       timeline=match[6])
        if device and device != current:
            raise ValueError('Changed shader adapter')
        device = current
        a, b = int(match[3]), int(match[4])
    return device


def save_sample(steps, timings, values, revision, elapsed):
    """The first measured save must also advance beyond both recovery frames."""
    rev, a, b = values
    if timings:
        last = timings[-1]
        before = last['revision'], last['a'], last['b']
    else:
        fixed = STEP.fullmatch(steps[-1])
        if not fixed or fixed[1] != '5' or fixed[2] != '5':
            raise ValueError('Missing recovery before timing')
        before = tuple(map(int, fixed.group(2, 3, 4)))
    if rev != revision or rev != before[0] + 1 or a <= before[1] or b <= before[2] or elapsed <= 0:
        raise ValueError('Mismatched or stale save observation')
    return dict(revision=rev, a=a, b=b, us=elapsed)


def write_png(path, rgba):
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data))
    rows = b''.join(b'\0' + rgba[i:i + 32] for i in range(0, len(rgba), 32))
    header = struct.pack('>IIBBBBB', 8, 8, 8, 6, 0, 0, 0)
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) +
                     chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))


def diff_report(folder, backend, system, steps, line, final_revision, measure=False, *, requested_target='dual'):
    if backend not in BACKENDS.get(system, ()):
        raise ValueError('Shader backend does not match the native window system')
    if requested_target != backend and (requested_target != 'dual' or backend == 'metal'):
        raise ValueError('Requested effect target does not include the renderer')
    _, window, frame, revision, scale, width, height, encoding, data = line.split()
    actual = bytes.fromhex(data)
    metadata = audit(steps, system, measure)
    if (int(revision) != final_revision or int(window) < 1 or int(frame) < 1
            or not 0 < float(scale) <= 16 or min(int(width), int(height)) < 8 or encoding not in ('0', '1')):
        raise ValueError('Invalid replacement window evidence')
    expected = bytes([255, 0, 0, 255]) * 64
    if len(actual) != len(expected):
        raise ValueError('incomplete readback')
    delta = [abs(a - b) for a, b in zip(expected, actual)]
    count = sum(max(delta[i:i+4]) > 2 for i in range(0, 256, 4))
    if count != 64 or any(abs(v - (0, 0, 255, 255)[i % 4]) > 2 for i, v in enumerate(actual)):
        raise ValueError('unexpected mismatch count')
    for name, pixels in [('expected', expected), ('actual', actual),
                         ('diff', bytes(255 if i % 4 == 3 else v for i, v in enumerate(delta)))]:
        write_png(folder / (name + '.png'), pixels)
    report = dict(**metadata, level='T2', input='TestContext', scenario='progress', steps=steps,
                  requested_target=requested_target,
                  backend=backend, window=int(window), frame=int(frame), revision=int(revision),
                  scale=float(scale), framebuffer=[int(width), int(height)],
                  encoding=['linear', 'srgb'][int(encoding)], region=[56, 6, 8, 8],
                  owner='demo/bar', value='25%', status='intentional-mismatch',
                  units='logical pixels sampled at device scale', tolerance=2, mismatches=count)
    with (folder / 'report.json').open('x', encoding='utf-8') as stream:
        json.dump(report, stream, indent=2)
    print('intentional diff:', folder, flush=True)
