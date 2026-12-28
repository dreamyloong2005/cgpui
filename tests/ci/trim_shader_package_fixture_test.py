"""B3 envelope and exclusive-publication tests. No compiler or GPU required."""
from contextlib import redirect_stderr, redirect_stdout
from hashlib import sha256
from io import StringIO
import json
from pathlib import Path
from struct import pack
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import trim_shader_package as tool


def fixture(magic, group=64, corrupt=None):
    # Minimal outer DXBC/SPIR-V headers only. These are not runnable programs.
    count = 3 if magic == b'CGCP' else 2
    header = pack('<4sI', magic, 1) + (pack('<I', group) if count == 3 else b'')
    stages, records = [], []
    for tag in range(1, 2 * count + 1):
        size = 32 + 4 * tag
        prefix = (pack('<4s20xI', b'DXBC', size) if tag <= count else
                  pack('<II', 0x07230203, 0x00010300))
        stage = prefix + bytes([tag]) * (size - len(prefix))
        if corrupt:
            stage = corrupt(tag, stage)
        stages.append(stage)
        records.append(pack('<III', tag, len(stage), tool.checksum(stage)) + stage)
    return header, stages, records


class TrimShaderPackage(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.source = self.root / 'program.cgmesh'
        self.output = self.root / 'trimmed.cgmesh'
        header, _, records = fixture(b'CGMP')
        self.original = header + b''.join(records)
        self.source.write_bytes(self.original)

    def test_v2_exact_records_and_report(self):
        for magic, extension, group in [(b'CGMP', '.cgmesh', None), (b'CGGM', '.cggraph', None),
                                        *((b'CGCP', '.cgcompute', g) for g in (32, 64, 128))]:
            header, stages, records = fixture(magic, group)
            original = header + b''.join(records)
            source = self.source.with_suffix(extension)
            source.write_bytes(original)
            for backend, target in [('dx12', 1), ('vulkan', 2)]:
                output = self.root / backend / (str(group) + extension)
                with self.subTest(magic=magic, backend=backend, group=group), redirect_stdout(StringIO()) as out:
                    tool.main([str(source), '--target', backend, '-o', str(output)])
                report = json.loads(out.getvalue())
                count = len(stages) // 2
                selected = range(count * (target - 1), count * target)
                expected = magic + pack('<I', 2) + header[8:] + pack('<I', target)
                expected += b''.join(records[i] for i in selected)
                self.assertEqual(output.read_bytes(), expected)
                self.assertEqual(source.read_bytes(), original)
                self.assertFalse(output.with_suffix(extension + '.json').exists())
                self.assertEqual((report['target'], report['target_id']), (backend, target))
                self.assertEqual(report.get('group_size'), group)
                for key, data in [('source', original), ('target', expected)]:
                    self.assertEqual(report[key + '_bytes'], len(data))
                    self.assertEqual(report[key + '_sha256'], sha256(data).hexdigest())
                self.assertEqual([(s['tag'], s['bytes'], s['sha256']) for s in report['stages']],
                                 [(i + 1, len(stages[i]), sha256(stages[i]).hexdigest()) for i in selected])
                with self.assertRaises(ValueError):
                    tool.trim(output, self.output.with_suffix(extension), backend)

    def test_reject_invalid_inputs_including_discarded_stages(self):
        good = self.original
        bad = [b'', b'CGEF' + good[4:], b'CGGM' + good[4:], good[:4] + pack('<I', 2) + good[8:],
               good[:8], good[:19], good[:-1], good + b'x', good[:-1] + b'9',
               good[:8] + pack('<I', 2) + good[12:], good[:12] + pack('<I', 1048580) + good[16:]]
        for tag, replacement in [(1, b'BAD!'), (2, b'DXBC' + bytes(24)), (3, b'BAD!'),
                                 (4, pack('<II', 0x07230203, 0x00010600))]:
            header, _, records = fixture(b'CGMP', corrupt=lambda i, s:
                                         replacement + s[len(replacement):] if i == tag else s)
            bad.append(header + b''.join(records))
        for data in bad:
            self.source.write_bytes(data)
            for backend in ('dx12', 'vulkan'):
                with self.assertRaises(ValueError):
                    tool.trim(self.source, self.output, backend)
                self.assertFalse(self.output.exists())
        path = self.source.with_suffix('.cgcompute')
        header, _, records = fixture(b'CGCP', 48)
        path.write_bytes(header + b''.join(records))
        with self.assertRaises(ValueError):
            tool.trim(path, self.output.with_suffix('.cgcompute'), 'dx12')

    def test_reject_dual_effect_even_with_matching_extension(self):
        source = self.source.with_suffix('.cgeffect')
        output = self.output.with_suffix('.cgeffect')
        header, _, records = fixture(b'CGEF')
        data = header + b''.join(records)
        source.write_bytes(data)
        for backend in ('dx12', 'vulkan'):
            with self.subTest(backend=backend), self.assertRaisesRegex(ValueError, 'S3/S4/S5'):
                tool.trim(source, output, backend)
            self.assertFalse(output.exists())
        self.assertEqual(source.read_bytes(), data)

    def test_no_overwrite_or_wrong_target(self):
        for output, target in [(self.source, 'dx12'), (self.output.with_suffix('.cggraph'), 'vulkan'),
                               (self.output, 'metal'), (self.output, 'DXIL')]:
            with self.assertRaises(ValueError):
                tool.trim(self.source, output, target)
        self.output.write_bytes(b'keep')
        with redirect_stderr(StringIO()), self.assertRaises(SystemExit) as error:
            tool.main([str(self.source), '--target', 'vulkan', '-o', str(self.output)])
        self.assertEqual(error.exception.code, 2)
        self.assertEqual(self.output.read_bytes(), b'keep')
        self.assertEqual(self.source.read_bytes(), self.original)

    def test_short_write_and_late_competing_writer(self):
        write = Path.write_bytes

        def short(path, data):
            return write(path, data[:4])

        def compete(path, data):
            written = write(path, data)
            write(self.output, b'first writer')
            return written

        for action in (short, compete):
            with patch.object(Path, 'write_bytes', action), self.assertRaises(OSError):
                tool.trim(self.source, self.output, 'dx12')
            self.assertEqual(self.source.read_bytes(), self.original)
            if action == short:
                self.assertEqual(list(self.root.iterdir()), [self.source])
            else:
                self.assertEqual(self.output.read_bytes(), b'first writer')
                self.assertEqual(set(self.root.iterdir()), {self.source, self.output})


if __name__ == '__main__':
    unittest.main()
