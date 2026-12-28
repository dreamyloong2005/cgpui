"""Synthetic transcripts for the native Progress probes. Never launch a window."""
import unittest

from progress_report import audit
from progress_timings_fixture_test import transcript


ADAPTER = 'llvmpipe (LLVM 22.1.8, 256 bits)'
DEVICE = f'system=wayland software=1 {ADAPTER}\n'
OBSERVATION = ''.join(f'vulkan seq={seq} nodes=3 slider={value}% {DEVICE}'
                      for seq, value in [(1, 25), (2, 75)])
CAPTURE = ''.join(f'window={window} seq={seq} dpi=1 size=400x240 slider={value}% pixel(60,10)={color} '
                  f'backend=vulkan {DEVICE}'
                  for window, seq, value, color in [(1, 2, 25, 'blue'), (1, 4, 75, 'green'), (2, 2, 25, 'blue')])
EFFECT = ''.join(f'{ADAPTER} software=1 dpi=1 frame={frame} slider={value}% effects=4 pixels=ok '
                 'system=wayland backend=vulkan\n'
                 for frame, value in [(2, 25), (4, 75)])
LIVE = f'adapter={ADAPTER} software=1 system=wayland backend=vulkan effects=0\n' + ''.join(
    f'phase={phase} revision={revision} two windows=ok focus=ok slider=75% pixels=ok '
    f'error={int(phase == 2)} width={128 if phase <= 2 else 200}\n'
    for phase, revision in enumerate([1, 1, 3, 4], 1))
REJECTED = '"/tmp/cgpui-live-48877368934/progress.live.json":2:37: expected #RRGGBB (rejected r2, keeping r1)\n'
CASES = {'observation': OBSERVATION, 'capture': CAPTURE, 'effect': EFFECT, 'live': LIVE,
         'combined': LIVE.replace('effects=0', 'effects=1')}


class ProgressReportTests(unittest.TestCase):
    def test_complete_software_runs_are_not_physical_evidence(self):
        for case, text in CASES.items():
            with self.subTest(case=case):
                error = REJECTED if case in ('live', 'combined') else ''
                info = audit(case, 'wayland', 'vulkan', text, error)
                self.assertEqual(info['system'], 'wayland')
                self.assertEqual(info['backend'], 'vulkan')
                self.assertEqual(info['adapter'], ADAPTER)
                self.assertIs(info['software'], True)
                self.assertEqual(info['physical'], 'unverified')

    def test_native_adapter_does_not_certify_physical_input(self):
        for system, backend in [('win32', 'dx12'), ('cocoa', 'metal'), ('x11', 'vulkan')]:
            text = OBSERVATION.replace('wayland', system).replace('vulkan', backend)
            text = text.replace(ADAPTER, 'Test GPU 100').replace('software=1', 'software=0')
            info = audit('observation', system, backend, text, '')
            self.assertEqual((info['system'], info['backend'], info['adapter']), (system, backend, 'Test GPU 100'))
            self.assertIs(info['software'], False)
            self.assertEqual(info['physical'], 'unverified')

    def invalid(self, case, text, error=''):
        with self.subTest(case=case, stdout=text, stderr=error), self.assertRaises(ValueError):
            audit(case, 'wayland', 'vulkan', text, error)

    def test_no_partial_reordered_duplicate_or_noisy_run(self):
        for case, text in CASES.items():
            error = REJECTED if case in ('live', 'combined') else ''
            lines = text.splitlines(keepends=True)
            for bad in [text + lines[-1], ''.join(lines[:-1]), ''.join(reversed(lines)), 'unexpected\n' + text]:
                self.invalid(case, bad, error)
            self.invalid(case, text, error + 'capture 0 status=0\n')
            self.invalid(case, text.replace('wayland', 'x11'), error)
            self.invalid(case, text.replace('vulkan', 'dx12'), error)

    def test_mixed_system_or_adapter_and_software_flag(self):
        for case in ('observation', 'capture', 'effect'):
            for old, new in [('wayland', 'x11'), (ADAPTER, 'Different GPU'), ('software=1', 'software=0')]:
                self.invalid(case, CASES[case].replace(old, new, 1))

    def test_observation_requires_both_exact_presentations(self):
        for old, new in [('seq=1', 'seq=0'), ('seq=2', 'seq=3'), ('nodes=3', 'nodes=2'),
                         ('vulkan', 'dx12'), ('slider=75%', 'slider=25%')]:
            self.invalid('observation', OBSERVATION.replace(old, new))

    def test_capture_is_an_advance_in_one_window_and_an_unchanged_child(self):
        self.invalid('capture', CAPTURE.replace('dpi=1', 'dpi=1.5', 1))
        self.invalid('capture', CAPTURE.replace('400x240', '410x240', 1))
        for old, new in [('window=2', 'window=1'), ('window=1 seq=4', 'window=2 seq=4'),
                         ('seq=4', 'seq=2'), ('seq=2', 'seq=0'), ('green', 'blue'), ('blue', 'green'),
                         ('75%', '25%'), ('400x240', '0x240'), ('dpi=1', 'dpi=0'), ('dpi=1', 'dpi=nan')]:
            self.invalid('capture', CAPTURE.replace(old, new))

    def test_effect_requires_advancing_frames_and_four_verified_effects(self):
        self.invalid('effect', EFFECT.replace('dpi=1', 'dpi=1.5', 1))
        for old, new in [('frame=4', 'frame=2'), ('frame=2', 'frame=0'), ('effects=4', 'effects=3'),
                         ('pixels=ok', 'pixels=bad'), ('75%', '25%'), ('dpi=1', 'dpi=0')]:
            self.invalid('effect', EFFECT.replace(old, new, 1))

    def test_live_requires_rollback_then_repair_and_deletion(self):
        self.invalid('combined', LIVE, REJECTED)
        self.invalid('live', CASES['combined'], REJECTED)
        for case in ('live', 'combined'):
            for old, new in [('phase=2 revision=1', 'phase=2 revision=2'), ('revision=3', 'revision=2'),
                             ('revision=4', 'revision=3'), ('phase=3', 'phase=4'), ('error=1', 'error=0'),
                             ('error=0', 'error=1'), ('focus=ok', 'focus=bad'), ('75%', '25%'),
                             ('two windows=ok', 'one window=ok'), ('pixels=ok', 'pixels=bad')]:
                self.invalid(case, CASES[case].replace(old, new, 1), REJECTED)

    def test_live_requires_one_matching_rejection_diagnostic(self):
        text = LIVE.replace('revision=4', 'revision=5').replace('revision=3', 'revision=4')
        text = text.replace('revision=1', 'revision=2')
        err = REJECTED.replace('r2', 'r3').replace('r1', 'r2')
        self.assertEqual(audit('live', 'wayland', 'vulkan', text, err)['rejection'],
                         dict(line=2, column=37, rejected=3, keeping=2))
        for case in ('live', 'combined'):
            self.invalid(case, CASES[case])
            self.invalid(case, CASES[case], REJECTED * 2)
            for old, new in [('rejected r2', 'rejected r3'), ('keeping r1', 'keeping r2'),
                             ('2:37:', '2:38:'), ('expected #RRGGBB', 'unrelated error'),
                             ('progress.live.json', 'other.json')]:
                self.invalid(case, CASES[case], REJECTED.replace(old, new))

    def test_layout_must_survive_rejection_and_reset_on_repair(self):
        for case in ('live', 'combined'):
            for old, new in [('error=1 width=128', 'error=1 width=200'),
                             ('width=200', 'width=128'), (' width=128', '')]:
                self.invalid(case, CASES[case].replace(old, new), REJECTED)

    def test_measured_and_functional_evidence_are_not_interchangeable(self):
        self.invalid('live', LIVE + '\n'.join(transcript()), REJECTED)
        for text in (LIVE, LIVE + '\n'.join(transcript(5))):
            with self.assertRaises(ValueError):
                audit('live', 'wayland', 'vulkan', text, REJECTED, measure=True)
        with self.assertRaises(ValueError):
            audit('combined', 'wayland', 'vulkan', CASES['combined'], REJECTED, measure=True)


if __name__ == '__main__':
    unittest.main()
