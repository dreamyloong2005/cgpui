"""Compare text_bidi_brackets_test with fixed-base, implicit Unicode 15.1 vectors through L2."""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import subprocess
from unicodedata import bidirectional
from urllib.request import urlopen

URL = 'https://www.unicode.org/Public/15.1.0/ucd/BidiCharacterTest.txt'
DIGEST = '18507f7ec57ec8155b7771dbc88f3e3201ad08eba4dba70e4e095ef628020fa8'


def corpus(data):
    if sha256(data).hexdigest() != DIGEST:
        raise ValueError('Expected original BidiCharacterTest.txt for Unicode 15.1.0')
    counts, queries, expected = Counter(), bytearray(), []
    for line, row in enumerate(data.decode('utf8').splitlines(), 1):
        if not row or row.startswith('#'):
            continue
        codes, base, resolved, levels, order = row.split(';')
        if base == '2':
            counts['auto'] += 1
            continue
        text = ''.join(chr(int(code, 16)) for code in codes.split())
        # X9 removals (including BN), and isolate initiators/terminators.
        if 'x' in levels or any('\u2066' <= c <= '\u2069' for c in text):
            counts['controls'] += 1
            continue
        levels = levels.split()
        if base != resolved or len(levels) != len(text):
            raise ValueError(f'Invalid fixed-base vector at line {line}')
        # The only multiscalar columns left here are brackets with NSMs.
        # Project L2 by retaining their bases, not by reordering marks in a glyph.
        starts, offset = {}, 0
        for i, c in enumerate(text):
            if bidirectional(c) != 'NSM':
                starts[i] = offset
            elif not i or levels[i] != levels[i - 1] or text[i - 1] not in '()':
                raise ValueError(f'Unexpected mark at line {line}')
            offset += len(c.encode())
        counts['marks' if len(starts) < len(text) else ('ltr' if base == '0' else 'rtl')] += 1
        logical = ''.join(levels[i] for i in starts)
        visual = ' '.join(str(starts[i]) for i in map(int, order.split()) if i in starts)
        queries.extend((base + text + '\n').encode())
        expected.append((line, f'{logical} {visual}'))
    if counts != dict(auto=28, controls=87, ltr=45797, rtl=45787, marks=8):
        raise ValueError(f'Unexpected scope: {counts}')
    return queries, expected, counts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('program', type=Path, help='built text_bidi_brackets_test executable')
    parser.add_argument('--source', type=Path, help='use the original Unicode file offline')
    args = parser.parse_args()
    if args.source:
        data = args.source.read_bytes()
    else:
        with urlopen(URL, timeout=30) as source:
            data = source.read(8 * 1024 * 1024)
    queries, expected, counts = corpus(data)
    result = subprocess.run([args.program.resolve(strict=True), '--corpus'], input=queries,
                            stdout=subprocess.PIPE, check=True, timeout=120)
    actual = result.stdout.decode('ascii').splitlines()
    if len(actual) != len(expected):
        parser.error(f'Expected {len(expected)} results, got {len(actual)}')
    failed = 0
    for (line, want), got in zip(expected, actual):
        if want != got:
            if failed < 10:
                print(f'BidiCharacterTest.txt:{line}: expected {want}; got {got}')
            failed += 1
    print(f'Unicode 15.1.0 through L2: LTR={counts["ltr"]} RTL={counts["rtl"]} '
          f'projected NSM={counts["marks"]}; excluded auto={counts["auto"]} '
          f'controls/BN={counts["controls"]}; checked={len(actual)} failed={failed}')
    return int(failed != 0)


if __name__ == '__main__':
    raise SystemExit(main())
