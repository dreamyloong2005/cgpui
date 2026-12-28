"""Check all Unicode 15.1 BidiCharacterTest and BidiTest scalar vectors through L2."""
import argparse
from collections import Counter
from hashlib import sha256
from io import BytesIO
from itertools import islice
from pathlib import Path
import subprocess
from urllib.request import urlopen

UCD = 'https://www.unicode.org/Public/15.1.0/ucd/'
PINS = {
    'BidiCharacterTest.txt': '18507f7ec57ec8155b7771dbc88f3e3201ad08eba4dba70e4e095ef628020fa8',
    'BidiTest.txt': '23413900dddcd2a246440f1f0cf27a3e1e62b3d0aebfa8f44ce241f5950fe956',
}
EXPECTED = {  # LTR, RTL, auto-LTR after expanding every bitset.
    'BidiCharacterTest.txt': (45849, 45830, 28),
    'BidiTest.txt': (256747, 256747, 256747),
}
# BidiTest exercises classes, not specific characters. Use one stable scalar
# per class with no paired brackets and no CR/LF bytes in the input protocol.
SCALAR = {
    'L': 'a', 'R': '\u05d0', 'AL': '\u0627', 'EN': '1', 'AN': '\u0661',
    'ES': '+', 'ET': '$', 'CS': ',', 'NSM': '\u0301', 'WS': ' ', 'ON': '!',
    'B': '\u2029', 'S': '\t', 'BN': '\u2060', 'LRE': '\u202a', 'RLE': '\u202b',
    'PDF': '\u202c', 'LRO': '\u202d', 'RLO': '\u202e', 'LRI': '\u2066',
    'RLI': '\u2067', 'FSI': '\u2068', 'PDI': '\u2069',
}


def read(name, source):
    stream = (source / name).open('rb') if source else urlopen(UCD + name, timeout=30)
    with stream:
        data = stream.read(8 * 1024 * 1024)
    if sha256(data).hexdigest() != PINS[name]:
        raise ValueError(f'Expected original {name} for Unicode 15.1.0')
    return data


def auto_base(classes):
    # BidiTest supplies levels and order but not the resolved base. P2/P3
    # ignore nested isolates, including an unmatched one through paragraph end.
    depth = 0
    for kind in classes:
        if kind in ('LRI', 'RLI', 'FSI'):
            depth += 1
        elif kind == 'PDI':
            depth = max(0, depth - 1)
        elif not depth and kind in ('L', 'R', 'AL'):
            return '0' if kind == 'L' else '1'
    return '0'


def vectors(name, data):
    levels = order = None
    for line, raw in enumerate(BytesIO(data), 1):
        row = raw.partition(b'#')[0].strip().decode('ascii')
        if not row:
            continue
        if name == 'BidiCharacterTest.txt':
            codes, base, resolved, logical, visual = row.split(';')
            text = ''.join(chr(int(code, 16)) for code in codes.split())
            yield line, base, text, f'{resolved};{logical};{visual}'
        elif row.startswith('@Levels:'):
            levels = ' '.join(row[8:].split())
        elif row.startswith('@Reorder:'):
            order = ' '.join(row[9:].split())
        else:
            tokens, mask = row.split(';')
            bits = int(mask, 16)
            if not 1 <= bits <= 7 or levels is None or order is None:
                raise ValueError(f'Invalid {name}:{line}')
            classes = tokens.split()
            text = ''.join(SCALAR[k] for k in classes)
            for bit, base in ((1, '2'), (2, '0'), (4, '1')):
                if bits & bit:
                    resolved = auto_base(classes) if base == '2' else base
                    yield line, base, text, f'{resolved};{levels};{order}'


def compare(program, name, data):
    rows = vectors(name, data)
    counts = Counter()
    failed = 0
    # Bound subprocess I/O and retained vectors. No process per row, and
    # no read/write deadlock if the child buffers output until EOF.
    while batch := list(islice(rows, 65536)):
        queries = ''.join(base + text + '\n' for _, base, text, _ in batch).encode()
        result = subprocess.run([program, '--scalars'], input=queries,
                                stdout=subprocess.PIPE, check=True, timeout=120)
        actual = result.stdout.decode('ascii').splitlines()
        if len(actual) != len(batch):
            raise ValueError(f'{name}:{batch[0][0]}: expected {len(batch)} results, got {len(actual)}')
        for (line, base, text, want), got in zip(batch, actual):
            counts[base] += 1
            if want != got:
                if failed < 10:
                    print(f'{name}:{line}: base={base} text={ascii(text)} expected {want}; got {got}')
                failed += 1
    if tuple(counts[b] for b in '012') != EXPECTED[name]:
        raise ValueError(f'Unexpected scope for {name}: {counts}')
    print(f'{name}: LTR={counts["0"]} RTL={counts["1"]} auto={counts["2"]} '
          f'checked={sum(counts.values())} failed={failed}', flush=True)
    return failed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('program', type=Path, help='built renderer test supporting --scalars')
    parser.add_argument('--source', type=Path, help='directory with both original Unicode files offline')
    args = parser.parse_args()
    program = args.program.resolve(strict=True)
    failed = sum(compare(program, name, read(name, args.source)) for name in PINS)
    total = sum(map(sum, EXPECTED.values()))
    print(f'Unicode 15.1.0 scalars through L2: checked={total} failed={failed}')
    return int(failed != 0)


if __name__ == '__main__':
    raise SystemExit(main())
