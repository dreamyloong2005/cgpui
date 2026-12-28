"""Opt-in H2 compiler regression: no simulated native frames or GPU result."""
import os
from pathlib import Path
from tempfile import TemporaryDirectory
import time
import unittest
from unittest.mock import patch

from live_effect_comparison import Comparison
from live_effect_package import LIVE, package_evidence
from live_effect_edits import edit, prepare, theme
from live_effect_syntax import SyntaxRejection
from live_effect_process import compilation
from live_effect_rejection import TargetRejection
from watch_effect import EffectWatch


def finish(watch):
    # Advance only the producer's debounce. The real compiler is synchronous.
    watch.poll()
    with compilation(time.monotonic() + 30), patch('watch_effect.time') as clock:
        clock.monotonic.return_value = watch.deadline + 1
        watch.poll()
    if not watch.ready:
        raise ValueError('Unstable compiler inputs')


@unittest.skipUnless(os.environ.get('CGPUI_TEST_EFFECT_TOOLS') == '1', 'requires Slang SDK, DXC and spirv-val')
class LiveEffectTools(unittest.TestCase):
    def test_actual_live_stages_and_recovery(self):
        self.check_updates(False)

    def test_other_target_publication(self):
        self.check_updates(True)

    def check_updates(self, reject):
        shared = Comparison()
        targets = ('dx12', 'vulkan', 'metal') if reject else ('dual', 'dx12', 'vulkan', 'metal')
        for target in targets:
            with self.subTest(target=target), TemporaryDirectory() as tmp:
                folder = Path(tmp).resolve()
                watch = EffectWatch(prepare(folder), folder / 'progress.live.json', folder,
                                    target=None if target == 'dual' else target)
                check = Comparison() if target == 'metal' else shared
                finish(watch)
                initial = package_evidence(folder, target)
                check.program(initial, target, 1)
                edit(folder, 1)
                finish(watch)
                self.assertEqual(package_evidence(folder, target), dict(initial, revision=2))
                edit(folder, 2)
                finish(watch)
                red = package_evidence(folder, target)
                self.assertEqual(red['revision'], 3)
                self.assertNotEqual(red['package_sha256'], initial['package_sha256'])
                # Only native runs can show that the consumer retained r3.
                if reject:
                    switch = TargetRejection(target, target, False)
                    watch = switch.advance(watch, folder, 3)
                    edit(folder, 3, reject_target=True)
                    finish(watch)
                    wrong = package_evidence(folder, switch.other, expected_config=theme(8))
                    self.assertEqual(wrong['revision'], 4)
                    self.assertEqual(wrong['dependencies'], red['dependencies'])
                    watch = EffectWatch(folder / 'progress.slang', watch.live, folder, target=target)
                    watch.revision = wrong['revision']
                else:
                    syntax = SyntaxRejection()
                    syntax.advance(watch, folder, 3)
                    good = [folder / ('progress.cgeffect' + suffix) for suffix in ('', '.json')]
                    before = [p.read_bytes() for p in good]
                    edit(folder, 3)
                    finish(watch)
                    syntax.advance(watch, folder, 4)
                    live = watch.path.read_bytes()
                    magic, rev, line, column, config, size, note = LIVE.unpack_from(live)
                    self.assertEqual((magic, rev, config, size), (b'CGL1', 4, 0, 0))
                    self.assertTrue(line and column and 0 < note == len(live) - LIVE.size)
                    self.assertIn(b'color.slang', live[LIVE.size:])
                    self.assertEqual([p.read_bytes() for p in good], before)
                edit(folder, 4)
                finish(watch)
                recovered = package_evidence(folder, target, expected_config=theme(20))
                check.program(recovered, target, 5)
                if not reject:
                    syntax.advance(watch, folder, 5)
                    syntax.finish(folder)
                    self.assertEqual(syntax.evidence['preserved'], red)
                    for step, expected in ((2, red), (4, recovered)):
                        edit(folder, step)
                        finish(watch)
                        self.assertEqual(syntax.verify_save(watch, folder), expected['package_sha256'])
