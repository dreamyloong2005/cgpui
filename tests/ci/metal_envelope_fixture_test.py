"""Regression controls for bounded reads of external shader packages."""
from io import BytesIO
import unittest

from resource_shader_fixture_test import metal, metal_compute, metal_graph, package
from offscreen_packages import checked_program, read_payloads
from shader_trial_inputs import _receipt


class MeasuredStream(BytesIO):
    def __init__(self, data, fragment=65536):
        super().__init__(data)
        self.fragment = fragment
        self.requests = []

    def read(self, n=-1):
        self.requests.append(n)
        if not 0 < n <= 65536:
            raise MemoryError(f'unbounded read request for {n} bytes')
        return super().read(min(self.fragment, n))


class MetalEnvelopeTest(unittest.TestCase):
    def test_small_files_never_request_the_maximum_envelope_allocation(self):
        for data in (metal(), b'CGMP' + metal()[4:], metal_compute(), metal_graph()):
            with self.subTest(magic=data[:4]):
                stream = MeasuredStream(data)
                result, _ = checked_program(stream, 'small', data[:4])
                self.assertEqual(result, data)
                self.assertIsInstance(result, bytes)
                self.assertLessEqual(max(stream.requests), 4096)

    def test_short_reads_are_not_eof_and_late_trailing_bytes_are_rejected(self):
        for magic in (b'CGEF', b'CGMP', b'CGCP', b'CGGM'):
            for target in (None, 1, 2):
                data = package(magic, target)
                for size in (1, 17, len(data)):
                    with self.subTest(magic=magic, target=target, size=size):
                        value, _ = read_payloads(MeasuredStream(data, size), 'partial', magic)
                        self.assertEqual(value, data)
                        for bad in (data[:-1], data + b'!', data[:-1] + bytes([data[-1] ^ 1])):
                            with self.assertRaises(ValueError):
                                read_payloads(MeasuredStream(bad, size), 'partial', magic)

    def test_large_stages_span_multiple_blocks(self):
        data = metal_compute(kernel=b' ' * 160000)
        stream = MeasuredStream(data)
        raw, stages = read_payloads(stream, 'stage', b'CGCP')
        self.assertEqual(raw, data)
        self.assertEqual(stages['msl_cs'], b' ' * 160000)
        self.assertIn(65536, stream.requests)

    def test_envelope_limit_keeps_one_extra_byte_even_on_fragmented_reads(self):
        # Scale the stage limit down here to check the exact last request.
        from unittest.mock import patch
        with patch('offscreen_packages.MAX_STAGE', 48):
            for magic, limit in ((b'CGCP', 12 + 6 * 60), (b'CGMP', 8 + 4 * 60)):
                stream = MeasuredStream(b'!' * (limit + 200), 13)
                with self.assertRaisesRegex(ValueError, 'bounded'):
                    read_payloads(stream, 'oversized', magic)
                self.assertEqual(stream.tell(), limit + 1)
                self.assertLessEqual(stream.requests[-1], 13)

    def test_receipt_limit_is_still_enforced_after_short_reads(self):
        from unittest.mock import Mock
        receipt = Mock()
        receipt.open.return_value = MeasuredStream(b' ' * 65537, 17)
        with self.assertRaisesRegex(ValueError, 'exceeds 64 KiB'):
            _receipt(receipt, b'', {}, None, 1)
        receipt.open.assert_called_once_with('rb')


if __name__ == '__main__':
    unittest.main()
