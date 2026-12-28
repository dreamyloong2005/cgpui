"""Check the single-window control against the real dual request producer, without a GPU."""
from collections import Counter
from pathlib import Path
import sys
import unittest
from unittest.mock import call, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import preview_reload_probe as dual
import preview_single_probe as single


class Peer:
    def __init__(self, paired=False, edit=None):
        self.last = 2 if paired else 1
        self.values = {'1': 25, '2': 75} if paired else {'1': 50}
        self.edit = edit
        self.requests = []
        self.steps = []
        self.revision, self.step, self.frame = 0, 50, 1

    def exchange(self, line, timeout):
        _, number, _, window, generation, command = line.split(' ', 5)
        self.requests.append(command)
        if command == 'windows':
            fields = f'a=1,1,1 b={self.last},1,1 capture=0 system=win32 backend=vulkan software=0 adapter=475055'
        elif command.startswith('reload '):
            self.step = 5 if '"fine-adjust"' in command else 50
            self.steps.append(self.step)
            self.revision = number
            self.frame += 1
            fields = f'revision={number} frame={self.frame} other={self.frame}'
        else:
            if command.startswith('act '):
                self.values[window] += self.step if command.endswith(' right') else -self.step
                self.frame += 1
            fields = (f'frame={self.frame} revision={self.revision} viewport=400,240 dpi=1 '
                      f'percent={self.values[window]} focused=1 root=0 demo/bar=1,2,3,4 demo/slider=5,6,7,8')
        if self.edit and number == self.edit[0]:
            fields = fields.replace(*self.edit[1:])
        return f'CG1 {number} {window} {generation} ok {fields} 0', b''


class SingleControl(unittest.TestCase):
    def test_entry_removes_child_and_rejects_other_frames(self):
        original = (dual.ROOT / 'examples/inspector/preview.cpp').read_text('utf-8')
        source = dual.entry(original)
        text = single.entry(source)
        self.assertNotIn('open_window(', text)
        self.assertIn('const auto b = cx.runtime.root_window_runtime_id();', text)
        self.assertIn('scene.set_percent(50);', text)
        self.assertIn('frame.window_runtime_id != b) return reload_trace::reject();', text)
        self.assertIn('reload_trace::frame(frame, false);', text)
        for bad in (original, text, source + 'lab::Progress scene;', source + 'cx.open_window(',
                    source.replace('CGPUI Preview B', 'moved'), source.replace('== b', '!= b')):
            self.assertRaises(ValueError, single.entry, bad)

    def test_identical_root_is_required_only_for_single(self):
        self.assertRaises(ValueError, dual.TimedClient, Peer(), 'win32', 'vulkan')
        self.assertRaises(ValueError, single.SingleClient, Peer(True), 'win32', 'vulkan')
        self.assertRaises(ValueError, single.SingleClient, Peer(), 'wayland', 'vulkan')
        for old, new in [('b=1,1,1', 'b=1,1,2'), ('b=1,1,1', 'b=1,2,1'), ('1,1,1', '0,1,1'),
                         ('1,1,1', '1,1'), ('1,1,1', '1,1,0'), ('capture=0', 'capture=1'),
                         ('win32', 'x11'), ('vulkan', 'dx12'), ('475055', 'zz')]:
            with self.subTest(replacement=new):
                self.assertRaises(ValueError, single.SingleClient, Peer(edit=('1', old, new)), 'win32', 'vulkan')
        peer = Peer()
        client = single.SingleClient(peer, 'win32', 'vulkan')
        self.assertEqual(client.targets, {'a': (1, 1)})
        self.assertEqual(client.device, ('475055', '0'))
        self.assertRaises(ValueError, client.call, 'tree', 'b')
        self.assertRaises(ValueError, client.call, 'tree', target=(1, 1))
        self.assertRaises(ValueError, client.call, 'windows')
        self.assertRaises(ValueError, client.call, 'capture')
        self.assertEqual(peer.requests, ['windows'])

    def test_matching_workload_and_gap(self):
        pair, one = Peer(True), Peer()
        dual.exercise(dual.TimedClient(pair, 'win32', 'vulkan'), 48, 0)
        client = single.SingleClient(one, 'win32', 'vulkan')
        with patch.object(single.time, 'sleep') as sleep:
            single.exercise(client, 48, 300)
        self.assertEqual(sleep.call_args_list, [call(.0003)] * 48)
        self.assertEqual(one.requests, pair.requests)
        self.assertEqual(one.steps, [5, 50] * 24)
        self.assertEqual(one.values, {'1': 50})
        self.assertEqual({r.window for r in client.requests}, {'a'})
        self.assertEqual(Counter(r.verb for r in client.requests), {'tree': 384, 'act': 194, 'reload': 48})

    def test_reject_divergent_reload_and_stale_state(self):
        # Requests 2+3 focus, 4+5 query, 6 reloads, 7+8 read the new revision.
        for edit in [('5', 'frame=3', 'frame=2'), ('6', 'other=4', 'other=5'),
                     ('6', '=4', '=3'), ('6', 'revision=6', 'revision=5'),
                     ('7', 'revision=6', 'revision=0'), ('8', 'focused=1', 'focused=0'),
                     ('9', 'percent=50', 'percent=51'), ('11', 'percent=45', 'percent=40')]:
            client = single.SingleClient(Peer(edit=edit), 'win32', 'vulkan')
            with self.subTest(edit=edit), self.assertRaises(RuntimeError):
                single.exercise(client, 2, 0)


if __name__ == '__main__':
    unittest.main()
