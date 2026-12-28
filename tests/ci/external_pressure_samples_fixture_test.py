"""CPU-only evidence for complete S6 pressure runs, not GPU benchmarks."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.dev.external_pressure_samples import parse


def fixture(backend='dx12', surface='win32', mode='queue', software=0):
    def reference(frame):
        for number, visible, scale, pixels in ((0, 1, 1, 912), (0, 1, 1, 912),
                                               (frame, 1, 2, 3216), (0, 0, 1, 912)):
            lines.append(f'external.reference frame={number} visible={visible} scale={scale} '
                         f'pixels={pixels} max_linear_byte_error=1')

    def checkpoint(stage, cycle):
        tag = f'stage={stage} cycle={cycle}'
        if surface != 'win32':
            lines.append(f'scene3d.process {tag} platform=linux rss_bytes=600 rss_anon_bytes=500 fds=12')
            return
        lines.append(f'scene3d.process {tag} platform=windows working_set_bytes=800 private_commit_bytes=400 handles=5')
        segments = 'local_usage_bytes=0 local_budget_bytes=600 non_local=unavailable non_local_hresult=-1'
        if stage == 'closed':
            segments = 'sample=unavailable reason=adapter_lookup hresult=-2'
        lines.append(f'scene3d.dxgi {tag} node=0 luid=9 {segments}')

    lines = [f'pressure.begin surface={surface} backend={backend} mode={mode} software={software} '
             'width=440 height=300 generation=1 adapter=Example GPU']
    reference(23)
    lines.append('pressure.warmup frames=120 cycles=30 created=30 retired=30 recorded=30 polls=90 errors=0')
    checkpoint('drained', 0)
    for i in range(1, 301):
        lines.append(f'pressure.cycle cycle={i} number={(i - 1) % 255 + 1} created={i} retired={i} recorded={i} '
                     f'polls={3 * i} errors=0 blocked={int(mode in ("queue", "reuse"))} live=1 producer_ns=1000 ready_ns=1000 '
                     'host_ns=5400 ui_ns=700,800,900,1000 submit_ns=0,20,30,40 present_ns=700,300,400,0')
        if i % 25 == 0:
            checkpoint('drained', i)
    reference(197)
    lines.append('pressure.end frames=1200 cycles=300 created=300 retired=300 recorded=300 polls=900 errors=0 generation=1')
    checkpoint('closed', 300)
    return '\n'.join(lines) + '\n'


class PressureSamples(unittest.TestCase):
    def test_native_backing_scale(self):
        hi = fixture().replace('width=440 height=300', 'width=660 height=450')
        run = parse(hi, 'dx12', 'win32', 'queue')
        self.assertEqual((run['width'], run['height']), (660, 450))
        with self.assertRaises(ValueError):
            parse(hi.replace('450 generation=', '451 generation='), 'dx12', 'win32', 'queue')

    def test_device_samples_and_memory(self):
        for backend, surface, mode in (('dx12', 'win32', 'queue'), ('vulkan', 'win32', 'inline'),
                                       ('vulkan', 'x11', 'queue'), ('vulkan', 'wayland', 'inline')):
            run = parse(fixture(backend, surface, mode).replace('\n', '\r\n'), backend, surface, mode)
            self.assertEqual((run['adapter'], run['software']), ('Example GPU', False))
            samples, memory = run['samples'], run['memory']
            self.assertEqual([x['cycle'] for x in samples], list(range(1, 301)))
            self.assertEqual((samples[254]['number'], samples[255]['number']), (255, 1))
            self.assertEqual(samples[-1]['ui_ns'], [700, 800, 900, 1000])
            self.assertEqual(samples[-1]['host_ns'], 5400)
            self.assertEqual([x['cycle'] for x in memory], [*range(0, 301, 25), 300])
            self.assertEqual(memory[-1]['stage'], 'closed')
            if surface == 'win32':
                self.assertEqual(memory[0]['local_usage_bytes'], 0)
                self.assertIsNone(memory[0]['non_local_usage_bytes'])
                self.assertIsNone(memory[-1]['local_usage_bytes'])
            else:
                self.assertEqual(memory[0]['rss_anon_bytes'], 500)

    def test_hardware_only_queues_and_explicit_software(self):
        for args in (('dx12', 'win32', 'queue'), ('dx12', 'win32', 'inline'), ('vulkan', 'x11', 'queue'),
                     ('dx12', 'x11', 'inline'), ('other', 'wayland', 'inline'), ('vulkan', 'wayland', 'other')):
            with self.subTest(args=args), self.assertRaises(ValueError):
                parse(fixture(*args, software=1), *args, allow_software=True)
        args = ('vulkan', 'wayland', 'inline')
        log = fixture(*args, software=1)
        for flag in (False, 'false', 1):
            with self.assertRaises(ValueError):
                parse(log, *args, allow_software=flag)
        self.assertTrue(parse(log, *args, allow_software=True)['software'])

    def test_reuse_requires_dx12_hardware_and_blocked_cycles(self):
        args = ('dx12', 'win32', 'reuse')
        log = fixture().replace('mode=queue', 'mode=reuse')
        run = parse(log, *args)
        self.assertEqual((run['backend'], run['mode']), ('dx12', 'reuse'))
        self.assertEqual(run['samples'], parse(fixture(), 'dx12', 'win32', 'queue')['samples'])
        for bad in (fixture(), log.replace('blocked=1', 'blocked=0', 1), fixture(*args, software=1)):
            with self.assertRaises(ValueError):
                parse(bad, *args)
        with self.assertRaises(ValueError):
            parse(log, *args, allow_software=True)
        for backend, surface in (('vulkan', 'win32'), ('vulkan', 'wayland'), ('dx12', 'x11')):
            with self.assertRaises(ValueError):
                parse(fixture(backend, surface, 'reuse'), backend, surface, 'reuse')

    def test_incomplete_or_corrupt_samples(self):
        log = fixture()
        for old, new in (
                ('backend=dx12', 'backend=vulkan'), ('width=440', 'width=441'), ('adapter=Example GPU', 'adapter='),
                ('frame=23', 'frame=197'), ('frame=197', 'frame=23'), ('error=1', 'error=2'), ('pixels=912', 'pixels=0'),
                ('warmup frames=120', 'warmup frames=119'), ('created=30', 'created=31'),
                ('cycle=25 platform', 'cycle=24 platform'),
                ('platform=windows', 'platform=linux'), ('luid=9', 'luid=8'), ('handles=5', 'handles=5 handles=5'),
                ('cycle=1 number=1', 'cycle=2 number=1'), ('cycle=256 number=1', 'cycle=256 number=256'),
                ('recorded=1 ', 'recorded=2 '), ('retired=1 ', 'retired=0 '), ('polls=3 ', 'polls=4 '),
                ('errors=0 blocked=1', 'errors=1 blocked=1'), ('blocked=1', 'blocked=0'), ('live=1', 'live=0'),
                ('producer_ns=1000', 'producer_ns=0'), ('ready_ns=1000', 'ready_ns=-1'),
                ('host_ns=5400', 'host_ns=5399'), ('host_ns=5400', f'host_ns={2**64}'),
                ('ui_ns=700,800', 'ui_ns=700'), ('ui_ns=700,800', 'ui_ns=700,0'),
                ('submit_ns=0,20', 'submit_ns=1,20'), ('present_ns=700,300', 'present_ns=700,781'),
                ('polls=900 errors=0 generation=1', 'polls=900 errors=0 generation=2'), ('stage=closed', 'stage=drained')):
            with self.subTest(change=old), self.assertRaises(ValueError):
                parse(log.replace(old, new, 1), 'dx12', 'win32', 'queue')

    def test_order_and_truncation(self):
        log = fixture()
        lines = log.splitlines(keepends=True)
        for i in (0, 1, 5, 6, 7, 8, 99, -4, -3, -2, -1):
            for copies in ('', lines[i] * 2):
                broken = lines.copy()
                broken[i] = copies
                with self.subTest(index=i, copies=len(copies)), self.assertRaises(ValueError):
                    parse(''.join(broken), 'dx12', 'win32', 'queue')
        for extra in ('\n', 'Validation Warning\n', 'external.reference\n'):
            with self.assertRaises(ValueError):
                parse(log + extra, 'dx12', 'win32', 'queue')


if __name__ == '__main__':
    unittest.main()
