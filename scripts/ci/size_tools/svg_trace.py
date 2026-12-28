"""Check image identity, native telemetry and independent control patches."""
from hashlib import sha256
from math import floor, isfinite


def parse(raw, workload, backend, mode, warmup=0, samples=0):
    lines = raw.decode('utf-8').splitlines()
    expected = {'start': 1, 'pixels': 4, 'steady': 1 + warmup + samples}[mode]
    if len(lines) != expected + 1 or mode == 'steady' and (samples < 1 or warmup < 1):
        raise ValueError('Incomplete SVG window trace')
    header, adapter = lines[0].split('\t', 1)
    tag, scene, actual, software, vendor, luid, width, height, scale = header.split()
    if ((tag, scene, actual) != ('svg-window-v1', workload, backend) or not adapter.strip()
            or software not in ('0', '1') or min(int(vendor), int(luid)) < 0
            or (width, height) != ('400', '240') or not isfinite(float(scale)) or not 0 < float(scale) <= 10):
        raise ValueError('Unexpected image probe or backend')
    device = dict(backend=actual, adapter=adapter, software=software == '1', vendor=int(vendor),
                  luid=int(luid), width=int(width), height=int(height), scale=float(scale))
    previous = 0
    rows = []
    for i, line in enumerate(lines[1:]):
        elapsed, frame, paint, submit, uploaded, alternate = map(int, line.split())
        phase = int(i == 2) if mode == 'pixels' else i % 2
        send = i == 0 or i == (2 if mode == 'pixels' else 1)
        if (elapsed <= previous or min(frame, paint, submit, uploaded) < 0 or submit > frame
                or alternate != phase or uploaded != (96 * 64 * 4 if send else 0)):
            raise ValueError(f'Unexpected image frame, upload or interval at {i}')
        rows.append((elapsed - previous, frame, paint, submit, uploaded))
        previous = elapsed
    values = dict(first_present_ns=rows[0][0], first_paint_ns=rows[0][2],
                  total_upload_bytes=sum(r[-1] for r in rows))
    if mode == 'steady':
        keys = ('interval_ns', 'frame_ns', 'paint_ns', 'submit_ns', 'upload_bytes')
        values.update(zip(keys, map(list, zip(*rows[1 + warmup:])), strict=True))
    return device, values


def readback(folder, device):
    width, height = (floor(device[axis] * device['scale'] + 0.5) for axis in ('width', 'height'))
    red, green, blue, black = (bytes.fromhex(color) for color in ('ff0000ff', '00ff00ff', '0000ffff', '000000ff'))
    hashes = []
    for i in range(3):
        raw = (folder / f'{i}.rgba').read_bytes()
        if len(raw) != width * height * 4:
            raise ValueError('Invalid native RGBA extent')
        # Sample both halves and the region vacated by the previous image.
        colors = (black, blue, green) if i == 1 else (red, blue, black)
        for x, color in zip((152, 200, 248), colors):
            for dy in range(-3, 4):
                for dx in range(-3, 4):
                    offset = ((height // 2 + dy) * width + int(x * width / 400) + dx) * 4
                    if raw[offset:offset+4] != color:
                        raise ValueError(f'Unexpected image patch: frame {i}, x={x}, dx={dx}, dy={dy}')
        hashes.append(sha256(raw).hexdigest())
    if hashes[0] != hashes[2] or hashes[0] == hashes[1]:
        raise ValueError('Image changed after returning to the cached texture')
    return dict(width=width, height=height, rgba_sha256=hashes)
