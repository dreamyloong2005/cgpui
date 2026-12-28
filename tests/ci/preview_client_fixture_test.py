"""CG1 client checks with in-memory receipts only. No preview process or display."""
from pathlib import Path
import sys
import unittest
from unittest.mock import Mock, call

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
from preview_client import Client, decode

WINDOWS = 'ok a=12,3,4 b=15,7,6 capture=0 system=x11 backend=vulkan software=1 adapter=475055'
FRAME = ('ok frame=5 revision=0 viewport=400,240 dpi=1.25 percent=25 focused=0 root=0 '
         'demo/bar=150,96,100,20 demo/slider=100,148,200,24')
IMAGE = FRAME + ' width=2 height=1 encoding=srgb'
CONTROLS = ' demo/controls=90,148,220,24 editing=0 children='
PAIR = FRAME + CONTROLS + 'demo/value:number,demo/slider:slider demo/value=90,148,50,24'
PIXELS = b'\0\n\xff\r' * 2


def windows(text=WINDOWS, number=1):
    return f'CG1 {number} 0 0 {text} 0', b''


def read(verb, text, pixels=b'', granted=False):
    header = f'CG1 2 12 3 {text} {len(pixels)}'
    return decode(header, pixels, 2, (12, 3), verb, granted)


class PreviewClientTests(unittest.TestCase):
    def test_session_numbers_and_bound_targets(self):
        child = Mock()
        child.exchange.side_effect = [windows(), (f'CG1 2 15 7 {FRAME} 0', b''),
                                      windows(WINDOWS.replace('15,7,6', '15,7,8'), 3)]
        client = Client(child, 'x11', 'vulkan')
        self.assertEqual(client.targets, {'a': (12, 3), 'b': (15, 7)})
        result = client.call('wait', 'b', '5 25', timeout_ms=2000)
        self.assertEqual((result.number, result.fields['percent']), (2, '25'))
        self.assertEqual(client.call('windows').status, 'ok')
        self.assertEqual(child.exchange.call_args_list, [
            call('CG1 1 10000 0 0 windows', timeout=13), call('CG1 2 2000 15 7 wait 5 25', timeout=5),
            call('CG1 3 3000 0 0 windows', timeout=6)])

    def test_handshake_binds_system_backend_grant_and_distinct_windows(self):
        for old, new in [('x11', 'wayland'), ('vulkan', 'dx12'), ('capture=0', 'capture=1'),
                         ('software=1', 'software=2'), ('475055', 'bad'), ('475055', 'xz'),
                         ('15,7,6', '12,7,6'), ('12,3,4', '12,0,4'), ('15,7,6', '15,7,0'),
                         ('12,3,4', '0,3,4'), ('a=', 'other='), ('ok ', 'ok name=private ')]:
            child = Mock()
            child.exchange.return_value = windows(WINDOWS.replace(old, new))
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                Client(child, 'x11', 'vulkan')
        child.exchange.return_value = windows('device')
        with self.assertRaises(RuntimeError):
            Client(child, 'x11', 'vulkan')

    def test_changed_window_generation_or_adapter_cannot_rebind_client(self):
        for old, replacement in [('15,7,6', '16,7,6'), ('15,7,6', '15,8,6'),
                                 ('software=1', 'software=0'), ('475055', '475056')]:
            child = Mock()
            child.exchange.side_effect = [windows(), windows(WINDOWS.replace(old, replacement), 2)]
            client = Client(child, 'x11', 'vulkan')
            with self.subTest(value=replacement), self.assertRaises(ValueError):
                client.call('windows')
            self.assertEqual(client.targets['b'], (15, 7))

    def test_invalid_deadlines_do_not_send_a_command(self):
        child = Mock()
        child.exchange.return_value = windows()
        client = Client(child, 'x11', 'vulkan')
        for timeout in [True, 0, 10001, 1.5]:
            with self.subTest(timeout=timeout), self.assertRaises(ValueError):
                client.call('tree', timeout_ms=timeout)
        child.exchange.assert_called_once()

    def test_overlapping_call_cannot_steal_a_reply_number(self):
        child = Mock()
        child.exchange.return_value = windows()
        client = Client(child, 'x11', 'vulkan')

        def respond(*args, **kwargs):
            with self.assertRaises(RuntimeError):
                client.call('tree', 'b')
            return f'CG1 2 12 3 {FRAME} 0', b''

        child.exchange.side_effect = respond
        self.assertEqual(client.call('tree').number, 2)
        self.assertEqual(client.number, 2)

    def test_receipt_requires_matching_version_number_window_generation_and_size(self):
        for prefix, size in [('CG2 2 12 3', 8), ('CG1 1 12 3', 8), ('CG1 2 15 3', 8),
                             ('CG1 2 12 4', 8), ('CG1 2 12 3', 0), ('CG1 2 12 3', 9)]:
            with self.subTest(prefix=prefix, size=size), self.assertRaises(ValueError):
                decode(f'{prefix} {IMAGE} {size}', PIXELS, 2, (12, 3), 'capture', True)

    def test_only_granted_capture_may_deliver_rgba8(self):
        child = Mock()
        child.exchange.side_effect = [windows(WINDOWS.replace('capture=0', 'capture=1')),
                                      (f'CG1 2 12 3 {IMAGE} 8', PIXELS)]
        self.assertEqual(Client(child, 'x11', 'vulkan', True).call('capture').pixels, PIXELS)
        self.assertEqual(read('capture', 'denied').status, 'denied')
        for verb, text, granted in [('capture', IMAGE, False), ('tree', FRAME, True),
                                    ('capture', 'denied', True), ('wait', FRAME, False)]:
            with self.subTest(verb=verb, text=text), self.assertRaises(ValueError):
                read(verb, text, PIXELS, granted)
        for old, new in [('srgb', 'bgra'), ('width=2', 'width=0'), ('height=1', 'height=2')]:
            with self.assertRaises(ValueError):
                read('capture', IMAGE.replace(old, new), PIXELS, True)

    def test_only_fixed_frame_fields_and_finite_geometry(self):
        for verb in ['tree', 'act', 'wait']:
            self.assertEqual(read(verb, FRAME.replace('focused=0', 'focused=1')).fields['root'], '0')
        with self.assertRaises(ValueError):
            read('act', FRAME)
        for old, new in [('frame=5', 'frame=0'), ('revision=0', f'revision={2**64}'), ('focused=0', 'focused=2'),
                         ('percent=25', 'percent=101'), ('root=0', 'root=1'), ('dpi=1.25', 'dpi=17'),
                         ('dpi=1.25', 'dpi=0'), ('400,240', '400,nan'), ('400,240', '-1,240'),
                         ('150,96', 'inf,96'), ('100,20', '0,20'), ('200,24', '200,-1'), ('200,24', '200'),
                         ('demo/bar=', 'text='), ('ok ', 'ok frame=1 '), ('ok ', 'ok path=private ')]:
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                read('tree', FRAME.replace(old, new))

    def test_controls_are_explicit_and_never_export_editor_pixels_or_text(self):
        empty = FRAME.split(' demo/slider=')[0] + CONTROLS + '-'
        for tree in [PAIR, empty, PAIR.replace('editing=0', 'editing=1'), FRAME + CONTROLS + 'demo/slider:number']:
            self.assertIn('children', read('tree', tree).fields)
        self.assertEqual(read('pick', 'ok hit=demo/value frame=5').fields['hit'], 'demo/value')
        with self.assertRaises(ValueError):
            read('capture', PAIR + ' width=2 height=1 encoding=srgb', PIXELS, True)
        for old, new in [('editing=0', 'editing=2'), ('editing=0', ''), ('number', 'slider'), ('number', 'text'),
                         ('demo/value:', 'demo/slider:'), ('demo/value:', 'demo/private:'), ('90,148', 'nan,148'),
                         ('demo/value=', 'draft='), ('ok ', 'ok text=private '), ('children=', 'children=-,'),
                         ('demo/value:number,', '')]:
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                read('tree', PAIR.replace(old, new))
        with self.assertRaises(ValueError):
            read('tree', PAIR.replace('editing=0', 'editing=1').replace('focused=0', 'focused=1'))
        with self.assertRaises(ValueError):
            read('act', empty)

    def test_pick_reload_and_rejection_have_separate_schemas(self):
        self.assertEqual(read('pick', 'ok hit=demo/slider frame=5').fields['hit'], 'demo/slider')
        self.assertEqual(read('reload', 'ok revision=2 frame=5 other=6').fields['other'], '6')
        error = read('reload', 'rejected revision=0 line=2 column=37')
        self.assertEqual(error.status, 'rejected')
        self.assertEqual(error.fields, dict(revision='0', line='2', column='37'))
        for verb, reply in [('pick', 'ok hit=demo/bar frame=5'), ('pick', 'ok hit=demo/slider frame=0'),
                            ('reload', 'ok revision=2 frame=5'), ('reload', 'ok revision=2 frame=0 other=6'),
                            ('reload', 'rejected'), ('tree', 'rejected'),
                            ('reload', f'rejected revision={2**64} line=2 column=37'),
                            ('reload', f'rejected revision=0 line=2 column={2**64}'),
                            ('reload', 'rejected revision=0 line=-1 column=2'),
                            ('reload', 'rejected revision=0 line=2 column=37 message=private')]:
            with self.subTest(reply=reply), self.assertRaises(ValueError):
                read(verb, reply)

    def test_error_replies_must_not_include_private_data(self):
        for status in ['stale', 'missing', 'timeout']:
            result = read('tree', status)
            self.assertEqual((result.status, result.fields, result.pixels), (status, {}, b''))
        for reply in ['stale value=private', 'timeout private', 'missing path=private', 'not-valid', 'private', 'ok']:
            with self.subTest(reply=reply), self.assertRaises(ValueError):
                read('tree', reply)


if __name__ == '__main__':
    unittest.main()
