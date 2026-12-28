"""Offline stack evidence: synthetic PE/MAP, no SEH or symbolizer subprocess."""
from hashlib import sha256
from pathlib import Path
from struct import pack_into
import unittest

from studio_msvc_ranges_test import BASE, DIRECTORY, PDATA, ROWS, image
from studio_msvc_symbols_test import LOAD, PUBLIC, STATIC, DOCK
from size_tools import studio_msvc_crash_frames as frames


ROOT = Path(__file__).resolve().parents[2]
PROBE = ROOT / 'scripts/ci/size_tools'
CPP = PROBE / 'studio_crash_probe.cpp'
PAINT = ROOT / 'src/dock/paint.cpp'
SYMBOLS = ['?raise_controlled@studio_crash@@YAXXZ', '?paint_panel@studio_crash@@YAXXZ', DOCK, 'main']
START = [0x1090, 0x1010, 0x10d0, 0x1050]
RETURN = [a + 12 for a in START]
EXPECTED = {hex(a - 1): name for a, name in zip(RETURN, SYMBOLS)}
HELPER = 0x1110


def pe():
    data = bytearray(image())
    pack_into('<I', data, DIRECTORY + 4, 5 * 12)
    pack_into('<I', data, PDATA + 8, 128)
    for i, addr in enumerate(sorted(START + [HELPER])):
        pack_into('<III', data, ROWS + i * 12, addr, addr + 32, 0x3000)
    data[1536] = 1  # version one, no flags
    return bytes(data)


def symbol(name, addr):
    return f' 0001:{addr-4096:08x} {name} {BASE+addr:016x} f paint.obj'


PUBLIC_ROWS = [symbol(name, addr) for name, addr in zip(SYMBOLS, START)]
MAP = '\r\n'.join([LOAD, PUBLIC, *PUBLIC_ROWS, STATIC, symbol('callback', HELPER), '']).encode()


def output():
    calls = ['RaiseException(', 'if (armed && painted', 'paint_panel(list,', 'host.paint(']
    rows = []
    for name, src, call in zip(SYMBOLS, (CPP, CPP, PAINT, CPP), calls):
        sites = [i for i, line in enumerate(src.read_text('utf8').splitlines(), 1) if line.strip().startswith(call)]
        rows.append((name, [name, f'{src}:{sites[-1]}:0']))
    return rows


class Frames(unittest.TestCase):
    def test_only_exact_chained_unwind_records_can_join_an_optimized_callback(self):
        # Like the actual MSVC /O2 build, the return address is in a
        # secondary range without a public entry of its own.
        raw = bytearray(pe())
        pack_into('<I', raw, DIRECTORY + 4, 7 * 12)
        for i, addr in enumerate([0x1010, 0x1030, 0x1040, *sorted(START[:1] + START[2:] + [HELPER])]):
            extra = i in (1, 2)
            pack_into('<III', raw, ROWS + 12*i, addr, addr + (16 if extra else 32),
                      0x3000 + (32*i if extra else 0))
        # One unwind code plus padding in the intermediate record.
        pack_into('<BBBB4xIII', raw, 1568, 0x21, 1, 1, 0, 0x1010, 0x1030, 0x3000)
        pack_into('<BBBBIII', raw, 1600, 0x21, 0, 0, 0, 0x1030, 0x1040, 0x3020)
        rvas = [RETURN[0], 0x1047, *RETURN[2:]]
        found = frames.locate(bytes(raw), MAP, rvas)
        self.assertEqual(list(found.items()), [(hex(pc-1), name) for pc, name in zip(rvas, SYMBOLS)])
        for at, value in [(1600, 1), (1600, 0x29), (1600, 0x20), (1602, 255),
                          (1604, 0x1040), (1608, 0x1041), (1612, 0x3000), (1576, 0x1030)]:
            bad = raw.copy()
            pack_into('<B' if at in (1600, 1602) else '<I', bad, at, value)
            with self.subTest(at=at, value=value), self.assertRaises(ValueError):
                frames.locate(bytes(bad), MAP, rvas)
        for start in (0x1030, 0x1042):
            with self.assertRaises(ValueError):
                frames.locate(bytes(raw), MAP + symbol('wrong', start).encode(), rvas)

    def test_report_order_not_image_order_and_helper_is_not_a_probe(self):
        for rvas in (RETURN, RETURN[:2] + [HELPER + 1] + RETURN[2:], RETURN + [HELPER + 1]):
            found = frames.locate(pe(), MAP, rvas)
            self.assertEqual(list(found.items()), list(EXPECTED.items()))

    def test_each_raw_pc_and_preceding_call_byte_must_belong_to_one_range(self):
        for invalid in (START[0], START[0] + 32, START[0] + 34, 0, -1, True, 1.5, '0x1030', 1 << 32):
            for rvas in ([invalid, *RETURN[1:]], [*RETURN, invalid]):
                with self.subTest(rvas=rvas), self.assertRaises(ValueError):
                    frames.locate(pe(), MAP, rvas)
        for rvas in ([], None, RETURN[:3], RETURN[::-1], RETURN[1:] + RETURN[:1],
                     [HELPER + 4, *RETURN], [*RETURN, RETURN[1]], [*RETURN, RETURN[2] + 1],
                     [RETURN[0], RETURN[2], RETURN[1], RETURN[3]]):
            with self.subTest(rvas=rvas), self.assertRaises(ValueError):
                frames.locate(pe(), MAP, rvas)

    def test_ambiguous_or_mismatched_exception_and_symbol_metadata(self):
        for old, new in ((LOAD, LOAD[:-2] + '10'), ('main', 'mainCRTStartup'), ('@studio_crash@@', '@wrong@@'),
                         ('0001:00000090', '0001:00000110'), (PUBLIC_ROWS[1], ''),
                         (PUBLIC_ROWS[2], symbol(DOCK, START[2] + 1)), (STATIC, STATIC + '\r\nmalformed'),
                         (STATIC, STATIC + '\r\n' + symbol('alias', START[0])),
                         (STATIC, symbol('inside', START[1] + 5) + '\r\n' + STATIC)):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                frames.locate(pe(), MAP.replace(old.encode(), new.encode(), 1), RETURN)
        changed = bytearray(pe())
        pack_into('<I', changed, ROWS, START[1] + 1)
        with self.assertRaises(ValueError):
            frames.locate(bytes(changed), MAP, RETURN)

    def test_source_locations_match_calls_and_not_first_unarmed_paint(self):
        rows = output()
        rows[2][1][1] = rows[2][1][1].replace(str(PAINT), str(ROOT / 'packages/dock/../../src/dock/paint.cpp'))
        result = frames.check_lines(ROOT, PROBE, rows)
        self.assertEqual([row['function'] for row in result], SYMBOLS)
        self.assertEqual([row['source_sha256'] for row in result], [
            sha256(path.read_bytes()).hexdigest() for path in (CPP, CPP, PAINT, CPP)])
        self.assertEqual([row['line'] for row in result], [int(row[1][1].rsplit(':', 2)[1]) for row in rows])
        first = next(n for n, line in enumerate(CPP.read_text('utf8').splitlines(), 1) if 'host.paint(' in line)
        rows[-1][1][1] = f'{CPP}:{first}:0'
        with self.assertRaises(ValueError):
            frames.check_lines(ROOT, PROBE, rows)

    def test_wrong_frames_names_paths_and_neighbor_lines_fail(self):
        rows = output()
        for invalid in (rows[1:], rows + rows[:1], rows[::-1], [(DOCK, rows[0][1]), *rows[1:]]):
            with self.assertRaises(ValueError):
                frames.check_lines(ROOT, PROBE, invalid)
        for index, (name, (_, position)) in enumerate(rows):
            path, line, _ = position.rsplit(':', 2)
            for invalid in ([], [name], [name, position, 'more'], [name + 'x', position],
                            [name, f'{ROOT / Path(path).name}:{line}:0'], [name, '??:0:0'],
                            [name, f'{path}:{int(line)+1}:0'], [name, f'{path}:{line}:-1']):
                data = rows.copy()
                data[index] = (name, invalid)
                with self.subTest(row=invalid), self.assertRaises(ValueError):
                    frames.check_lines(ROOT, PROBE, data)


if __name__ == '__main__':
    unittest.main()
