"""Synthetic MAP rows against known disjoint PE ranges; no program launch."""
import json
import unittest

from studio_msvc_ranges_test import BASE, image
from studio_symbols_test import INPUTS, PUBLIC, STATIC, sample
from size_tools.studio_msvc_text import describe


HEADER = b' Preferred load address is 0000000140000000'


def row(offset, owner=b'main.obj', *, segment=1, drift=0):
    return (b' %04x:%08x private_name %016x f i ' %
            (segment, offset, BASE + 0x1000 + offset + drift)) + owner


class TextBytes(unittest.TestCase):
    def test_file_coverage_is_disjoint_and_not_adjacent_symbol_distance(self):
        mapping = sample(HEADER, PUBLIC, row(16), row(64, b'progress.obj'), STATIC, row(272, b'MAIN.obj'))
        record = describe(image(), mapping, INPUTS)
        self.assertEqual(record['ranges_by_kind']['direct'], 3)
        self.assertEqual(record['bytes_by_kind']['direct'], 352)
        self.assertEqual(record['direct_bytes_by_package'], {'cgpui_component-lab': 352})
        self.assertEqual(record['direct_bytes_by_object'], {'cgpui_component-lab/main.obj': 256,
                                                            'cgpui_component-lab/progress.obj': 96})
        self.assertEqual(record['outside_ranges_bytes'], 128)
        self.assertEqual(record['file_tail_bytes'], 32)
        self.assertEqual(record['file_tail_bytes'] + record['outside_ranges_bytes'] +
                         sum(record['bytes_by_kind'].values()), record['file_bytes'])
        self.assertNotIn('private_name', json.dumps(record))

    def test_no_double_counting_or_credit_for_interior_and_folded_entries(self):
        mapping = sample(HEADER, PUBLIC, row(16), row(64), row(65), STATIC, row(16), row(271))
        record = describe(image(), mapping, INPUTS)
        self.assertEqual(record['bytes_by_kind']['shared_entry'], 48)
        self.assertEqual(record['bytes_by_kind']['interior_entry'], 96)
        self.assertEqual(record['bytes_by_kind']['no_entry'], 208)
        self.assertFalse(record['direct_bytes_by_package'])
        self.assertEqual(sum(record['ranges_by_kind'].values()), 3)

    def test_ambiguous_inputs_libraries_and_synthetic_ltcg_are_not_direct(self):
        mapping = sample(HEADER, PUBLIC, row(16, b'TEST.obj'), row(64, b'lib:main.obj'),
                         STATIC, row(272, b'* CIL library *:* CIL module *'))
        with self.assertRaises(ValueError):
            describe(image(), mapping, INPUTS)
        record = describe(image(), mapping, INPUTS, ltcg=True)
        self.assertEqual(record['bytes_by_kind']['ambiguous'], 48)
        self.assertEqual(record['bytes_by_kind']['other'], 96)
        self.assertEqual(record['bytes_by_kind']['cil'], 208)
        self.assertFalse(record['direct_bytes_by_object'])

    def test_drift_and_incomplete_records_reject(self):
        valid = sample(HEADER, PUBLIC, row(16), STATIC)
        for data in (sample(HEADER, valid), valid.replace(HEADER, b''), valid.replace(HEADER, HEADER[:-1] + b'1'),
                     sample(HEADER, PUBLIC, STATIC), sample(HEADER, PUBLIC, row(16)),
                     sample(valid, row(16, segment=2)), sample(valid, row(16, drift=1)),
                     sample(valid, row(480)), sample(valid, b'trailing')):
            with self.subTest(data=data), self.assertRaises(ValueError):
                describe(image(), data, INPUTS)
        for inputs in ([], ['../main.obj']):
            with self.assertRaises(ValueError):
                describe(image(), valid, inputs)


if __name__ == '__main__':
    unittest.main()
