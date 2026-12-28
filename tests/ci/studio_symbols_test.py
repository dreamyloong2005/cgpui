"""MSVC link-map evidence: count address sharing without assigning bytes to symbols."""
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools.studio_symbols import summarize


PUBLIC = b'  Address         Publics by Value              Rva+Base               Lib:Object'
STATIC = b' Static symbols'
INPUTS = ['obj/cgpui_component-lab/main.obj', 'obj/cgpui_component-lab/a1/progress.obj',
          'obj/vendor_lunasvg/src/graphics.obj', 'obj/cgpui_ui/first/test.obj',
          'obj/cgpui_ui/second/TEST.obj', 'obj/cgpui_example-studio/graphics.obj']


def sample(*rows):
    return b'\r\n'.join(rows) + b'\r\n'


class StudioSymbolsTests(unittest.TestCase):
    def test_ltcg_synthetic_data_is_checked_but_not_a_function(self):
        data = b' 0003:000131f0 _Avx2WmemEnabled 00000001403161f0     * CIL library *:* CIL module *'
        code = b' 0001:000001a0 real 00000001400011a0 f main.obj'
        checked = []
        result = summarize(sample(PUBLIC, code, data, STATIC), INPUTS, ltcg=True,
                           check_symbol=lambda symbol, owner: checked.append((symbol, owner)))
        self.assertEqual(checked[-1], (b'_Avx2WmemEnabled', b'* cil library *:* cil module *'))
        self.assertEqual((result['function_rows'], result['cil_function_rows']), (1, 0))
        with self.assertRaises(ValueError):
            summarize(sample(PUBLIC, code, data, STATIC), INPUTS)
        for bad in (data[:-2], data + b' extra.obj', data.replace(b' * CIL library', b' f * CIL library'),
                    data.replace(b' * CIL library', b' i * CIL library'), data.replace(b'0003:', b'XYZ:')):
            with self.subTest(row=bad), self.assertRaises(ValueError):
                summarize(sample(PUBLIC, code, bad, STATIC), INPUTS, ltcg=True)

    def test_ltcg_synthetic_owner_not_a_direct_object(self):
        row = b' 0001:000001a0  ??_ESeries@charts@cgpui@@UEAAPEAXI@Z 00000001400011a0 f i * CIL library *:* CIL module *'
        data = sample(PUBLIC, row, STATIC, b' 0001:000001a0  alias 00000001400011a0 f main.obj')
        checked = []
        result = summarize(data, INPUTS, ltcg=True, check_symbol=lambda s, o: checked.append((s, o)))
        self.assertEqual(len(checked), 2)
        self.assertIn(b'Series', checked[0][0])
        self.assertEqual(result['function_rows'], 2)
        self.assertEqual(result['distinct_function_addresses'], 1)
        self.assertEqual(result['function_rows_by_owner'], {'cgpui_component-lab': 1})
        self.assertEqual(result['cil_function_rows'], 1)
        self.assertEqual(result['other_function_rows'], 0)
        with self.assertRaises(ValueError):
            summarize(data, INPUTS)
        for bad in [row[:-2], row.replace(b'library', b'wrong'), row + b' extra.obj',
                    row.replace(b'f i', b'x i'), row.replace(b'0001:', b'123:')]:
            with self.subTest(row=bad), self.assertRaises(ValueError):
                summarize(sample(PUBLIC, bad, STATIC), INPUTS, ltcg=True)

    def test_shared_addresses_and_ambiguous_basenames(self):
        data = sample(
            b'Ignored local paths: D:/secret/',
            b' 0001:00000000  ignored 0000000140000000 f main.obj',
            PUBLIC, b'',
            b' 0001:00000001  hidden_name 0000000140000001 f i MAIN.obj',
            b' 0001:00000001  another 0000000140000001 f  test.obj',
            b' 0001:00000001  another 0000000140000001 f  libc:main.obj',
            b' 0002:00000003  data 0000000140000003      progress.obj',
            b' entry point at        0001:00000001', STATIC, b'',
            b' 0001:00000002  ??__Evalue 0000000140000002 f graphics.obj',
            b' 0001:00000002  ??__Eother 0000000140000002 f libc:value.obj',
            b' 0001:00000003  ?ordinary 0000000140000003 f \\path\\main.obj')
        result = summarize(data, INPUTS)
        self.assertEqual(result['function_rows'], 6)
        self.assertEqual(result['distinct_function_addresses'], 3)
        self.assertEqual(result['shared_function_addresses'], 2)
        self.assertEqual(result['other_function_rows'], 3)
        self.assertEqual(result['function_rows_by_owner'], {'cgpui_component-lab': 1})
        self.assertEqual(result['ambiguous_object_rows'], {'graphics.obj': 1, 'test.obj': 1})
        self.assertEqual(result['ambiguous_initializer_rows'], {'graphics.obj': 1})
        self.assertEqual(result['dynamic_initializer_rows'], {})
        self.assertEqual(result['example_object_rows'], {
            'cgpui_component-lab/main.obj': 1, 'cgpui_component-lab/progress.obj': 0})
        for hidden in ('secret', 'path', 'hidden_name', '??__E', 'libc:', '000000014'):
            self.assertNotIn(hidden, json.dumps(result))

    def test_initializer_functions_are_not_destructors_or_data(self):
        data = sample(
            PUBLIC,
            b' 0001:00000000  ??__Ecolor 0000000140001000 f graphics.obj',
            b' 0001:00000001  ??__Fcolor 0000000140001001 f graphics.obj',
            b' 0002:00000002  ??__Ecolor 0000000140001002   graphics.obj',
            STATIC,
            b' 0001:00000003  ??__Efoo 0000000140001003 f main.obj')
        result = summarize(data, INPUTS[:-1])
        self.assertEqual(result['function_rows_by_owner'], {'vendor_lunasvg': 2, 'cgpui_component-lab': 1})
        self.assertEqual(result['dynamic_initializer_rows'], {
            'vendor_lunasvg/graphics.obj': 1, 'cgpui_component-lab/main.obj': 1})

    def test_reject_incomplete_or_unsupported_maps(self):
        function = b' 0001:00000000  name 0000000140001000 f main.obj'
        for parts in [(PUBLIC, function), (STATIC, function), (STATIC, PUBLIC, function),
                      (PUBLIC, STATIC), (PUBLIC, function.replace(b' f ', b' '), STATIC),
                      (PUBLIC, function, STATIC, b'0001:abcd bad f main.obj'),
                      (PUBLIC, function, STATIC, function.replace(b' f ', b' f x '))]:
            with self.subTest(parts=parts), self.assertRaises(ValueError):
                summarize(sample(*parts), INPUTS)
        for name in ('D:/folder/main.obj', 'obj/../../main.obj', 'obj/foo/bar/../x.obj'):
            with self.assertRaises(ValueError):
                summarize(sample(PUBLIC, function, STATIC), [name])


if __name__ == '__main__':
    unittest.main()
