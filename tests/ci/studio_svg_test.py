"""SVG archive selection, positive control and experiment isolation."""
from dataclasses import replace
from pathlib import Path
from subprocess import CalledProcessError
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from studio_image_codec_inputs import LEAF

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import studio_svg as svg
from size_tools.studio_links import Link

OBJECTS = (['obj/cgpui_ui/svg_icon.obj', 'obj/cgpui_example-maps/main.obj']
           + [f'obj/vendor_lunasvg/x/unit{i}.obj' for i in range(10)]
           + [f'obj/vendor_plutovg/y/unit{i}.obj' for i in range(10, 21)]
           + [f'obj/cgpui_renderer/z/src/{name}.obj' for name in sorted(svg.HANDLERS)])
SAMPLE = Link(OBJECTS, ['shell32.lib'], {})
CONTROLS = ({name: SAMPLE for name in svg.CONTROLS}, {name: {} for name in svg.CONTROLS})


class SvgArchiveTests(unittest.TestCase):
    def test_only_vendor_and_renderer_svg_objects(self):
        selected = svg.groups(OBJECTS)
        self.assertEqual(selected['vendors'], OBJECTS[2:23])
        self.assertEqual(selected['with_handlers'], OBJECTS[2:])
        for changed in (OBJECTS[:-1], OBJECTS[3:], OBJECTS + ['obj/cgpui_renderer/svg_more.obj'],
                        OBJECTS[:3] + OBJECTS[2:3] + OBJECTS[4:]):
            with self.assertRaises(ValueError):
                svg.groups(changed)

    def test_two_archives_and_a_positive_test_in_each(self):
        with (patch.object(svg, 'controls', return_value=CONTROLS),
              patch.object(svg, 'verified_edges', return_value={'lab_empty': SAMPLE}),
              patch.object(svg, 'measure', return_value={}) as measure,
              patch.object(svg.subprocess, 'run') as run):
            result = svg.trial(Path('target/bin'), {'consumers': {'lab_empty': {}}}, Path('link.exe'))
        self.assertEqual([c.args[3] for c in measure.call_args_list], ['lab_empty', *svg.CONTROLS] * 2)
        self.assertTrue(result['controls_passed'])
        self.assertEqual([c.args[0][3:] for c in run.call_args_list], [OBJECTS[2:23], OBJECTS[2:]])

    def test_different_inputs_or_failed_test_prevent_results(self):
        different = [p.replace('/x/', '/stale/') for p in OBJECTS]
        with (patch.object(svg, 'controls', return_value=CONTROLS),
              patch.object(svg, 'verified_edges', return_value={'lab_empty': replace(SAMPLE, objects=different)}),
              patch.object(svg.subprocess, 'run') as run, self.assertRaisesRegex(ValueError, 'identical')):
            svg.trial(Path('target/bin'), {'consumers': {'lab_empty': {}}}, Path('link.exe'))
        run.assert_not_called()
        with (patch.object(svg.subprocess, 'run') as run, self.assertRaisesRegex(ValueError, 'did not pass')):
            run.return_value.returncode = 0
            run.return_value.stdout = b'\n'.join(n.encode() + b' ... ok' for n in svg.CONTROLS[:-1])
            svg.controls(Path('target/bin'), Path('link.exe'), Path('tmp'))

    def test_archive_comparison_requires_the_same_codec_layout_in_controls(self):
        with (patch.object(svg, 'controls', return_value=CONTROLS),
              patch.object(svg, 'verified_edges', return_value={'lab_empty': replace(SAMPLE, owners={LEAF: 2})}),
              patch.object(svg.subprocess, 'run') as run, self.assertRaisesRegex(ValueError, 'codec')):
            svg.trial(Path('target/bin'), {'consumers': {'lab_empty': {}}}, Path('link.exe'))
        run.assert_not_called()

    def test_only_run_control_and_reject_import_changes(self):
        with TemporaryDirectory() as temp:
            folder = Path(temp)
            exe = folder / 'trial.exe'
            exe.write_bytes(b'link')
            exe.with_suffix('.map').write_bytes(
                b'Address Publics by Value Rva+Base Lib:Object\n'
                b'0001:00000000 ??__Evalue 0000000140001000 f svg_group:graphics.obj\nStatic symbols\n')
            archive = folder / 'group.lib'
            pe = dict(sections=[dict(name='.text', file_bytes=4)], other_file_bytes=0, direct_imports=['one.dll'])
            baseline = dict(exe_bytes=4, pe=pe)

            def measure(name):
                return svg.measure(Path('link.exe'), folder, folder, name, SAMPLE, baseline, OBJECTS[2:], archive)

            with (patch.object(svg, 'relink', return_value=exe) as link,
                  patch.object(svg.windows, 'inspect', return_value=pe) as inspect,
                  patch.object(svg.subprocess, 'run') as run):
                self.assertEqual(measure('lab_empty')['svg_initializer_rows'], 1)
                self.assertEqual(link.call_args.args[4:], (OBJECTS[:2], [str(archive), 'shell32.lib']))
                run.assert_not_called()
                run.side_effect = CalledProcessError(11, 'failed pixel test')
                for name in svg.CONTROLS:
                    with self.assertRaises(CalledProcessError):
                        measure(name)
                inspect.return_value = pe | {'direct_imports': ['extra.dll']}
                with self.assertRaisesRegex(ValueError, 'imports changed'):
                    measure('lab_empty')


if __name__ == '__main__':
    unittest.main()
