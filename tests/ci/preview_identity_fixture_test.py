"""Check restoration receipts without starting a process or opening a display."""
from pathlib import Path
import sys
import unittest
from unittest.mock import Mock, call

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
from preview_client import Client, decode
from preview_client_fixture_test import WINDOWS, windows

SEEDS = {1: 'v1 75 demo/slider 25 -', 2: 'v2 0.75 demo/slider 0.25 -'}


class PreviewIdentityTests(unittest.TestCase):
    def test_unseeded_windows_always_exclude_schema(self):
        child = Mock()
        child.exchange.side_effect = [windows(), windows(WINDOWS + ' schema=1', 2)]
        client = Client(child, 'x11', 'vulkan')
        self.assertEqual(client.schema, 1)
        self.assertIs(type(client.schema), int)
        with self.assertRaises(ValueError):
            client.call('windows')
        child.exchange.side_effect = [windows(WINDOWS + ' schema=1')]
        with self.assertRaises(ValueError):
            Client(child, 'x11', 'vulkan')

    def test_restored_windows_confirm_schema_each_time_but_send_seed_once(self):
        for version, seed in SEEDS.items():
            with self.subTest(version=version):
                child = Mock()
                info = f'{WINDOWS} schema={version}'
                child.exchange.side_effect = [windows(info), windows(info.replace('12,3,4', '12,3,7'), 2)]
                client = Client(child, 'x11', 'vulkan', seed=seed)
                self.assertEqual(client.schema, version)
                self.assertIs(type(client.schema), int)
                self.assertEqual(client.call('windows').fields['schema'], str(version))
                self.assertEqual(child.exchange.call_args_list, [
                    call('CG1 1 10000 0 0 windows restore ' + seed, timeout=13),
                    call('CG1 2 3000 0 0 windows', timeout=6)])

    def test_missing_unknown_duplicate_and_mismatched_versions_cannot_bind_or_rebind(self):
        for version, seed in SEEDS.items():
            valid = f'{WINDOWS} schema={version}'
            for extra in ('', ' schema=0', ' schema=3', ' schema=01', ' schema=v2',
                          f' schema={3 - version}', f' schema={version} schema={version}',
                          f' schema={version} secret=x'):
                with self.subTest(version=version, extra=extra):
                    child = Mock()
                    child.exchange.side_effect = [windows(WINDOWS + extra)]
                    with self.assertRaises(ValueError):
                        Client(child, 'x11', 'vulkan', seed=seed)
                    child.exchange.side_effect = [windows(valid), windows(WINDOWS + extra, 2)]
                    client = Client(child, 'x11', 'vulkan', seed=seed)
                    with self.assertRaises(ValueError):
                        client.call('windows')
                    self.assertEqual(client.schema, version)
                    self.assertEqual(client.targets, {'a': (12, 3), 'b': (15, 7)})
                    self.assertEqual(client.device, ('475055', '1'))

    def test_unknown_seed_does_not_become_valid_even_with_a_successful_receipt(self):
        for tag in ('v3', 'v01', 'v10', 'V1', '1', ''):
            child = Mock()
            child.exchange.return_value = windows(WINDOWS + ' schema=1')
            with self.subTest(tag=tag), self.assertRaises(ValueError):
                Client(child, 'x11', 'vulkan', seed=tag + ' 75 - 25 -')

    def test_restore_still_binds_device_and_grants(self):
        valid = WINDOWS + ' schema=2'
        for old, new in [('475055', '475056'), ('capture=0', 'capture=1'), ('12,3,4', '12,4,7'),
                         ('vulkan', 'dx12'), ('x11', 'wayland'), ('software=1', 'software=0')]:
            child = Mock()
            child.exchange.side_effect = [windows(valid), windows(valid.replace(old, new), 2)]
            client = Client(child, 'x11', 'vulkan', seed=SEEDS[2])
            with self.subTest(new=new), self.assertRaises(ValueError):
                client.call('windows')

    def test_handoff_defaults_to_first_live_window(self):
        child = Mock()
        child.exchange.side_effect = [windows(), ('CG1 2 12 3 ok 0', b'')]
        client = Client(child, 'x11', 'vulkan')
        self.assertEqual(client.call('handoff', argument='hold').status, 'ok')
        child.exchange.assert_called_with('CG1 2 3000 12 3 handoff hold', timeout=6)

    def test_handoff_acknowledges_only_empty_success_or_standard_errors(self):
        def reply(text, payload=b''):
            return decode(f'CG1 2 12 3 {text} {len(payload)}', payload, 2, (12, 3), 'handoff', True)

        for status in ('ok', 'stale', 'timeout', 'schema', 'denied'):
            receipt = reply(status)
            self.assertEqual((receipt.status, receipt.fields, receipt.pixels), (status, {}, b''))
        for text in ('ok schema=1', 'ok frame=1', 'stale value=private', 'rejected', 'bad'):
            with self.subTest(text=text), self.assertRaises(ValueError):
                reply(text)
        with self.assertRaises(ValueError):
            reply('ok', b'x')
        with self.assertRaises(ValueError):
            decode('CG1 2 12 3 ok 0', b'', 2, (12, 3), 'unknown', False)


if __name__ == '__main__':
    unittest.main()
