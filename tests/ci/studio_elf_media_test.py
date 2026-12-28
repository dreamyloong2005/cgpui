"""Synthetic ELF links: only the Linux media consumers may include the MJPEG adapter."""
from pathlib import Path
import sys
import unittest

from studio_image_codec_inputs import codec_inputs

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools.svg_elf_graph import objects, owners
from size_tools.svg_targets import STUDIO, targets

MJPEG = 'cgpui_media-mjpeg'
MJPEG_OBJECTS = [f'obj/{MJPEG}/0123abcd/__ws/src/media/mjpeg/{stem}.o'
                 for stem in ('jpeg_frame', 'jpeg_scan', 'mjpeg')]
PLAYERS = ('lab_media', 'lab_studio', STUDIO)


def component_inputs(name):
    archive, devices = 'cgpui_maps-archive', 'cgpui_media-pulse-devices'
    probes = 'cgpui_tests-svg-windows'
    paths = [f'obj/{owner}/0123abcd/entry.o' for owner in owners(name) - {archive, devices, MJPEG, probes}]
    paths.extend(codec_inputs('o'))
    if name in ('lab_bitmap_window', 'lab_svg_window'):
        entry = 'bitmap' if name == 'lab_bitmap_window' else 'vector'
        paths.extend(f'obj/{probes}/0123abcd/{stem}.o' for stem in (entry, 'trace', 'window'))
    if name in PLAYERS:
        paths.extend(MJPEG_OBJECTS)
    if name == 'lab_media':
        paths.extend(f'obj/{devices}/0123abcd/__ws/src/media/pulse/{stem}.o'
                     for stem in ('pulse_devices', 'pulse_watch'))
    if name == 'lab_maps':
        paths.extend(f'obj/{archive}/0123abcd/__ws/src/maps/{stem}.o' for stem in ('archive', 'archive_index'))
    return paths


class ElfMediaTests(unittest.TestCase):
    def test_mjpeg_requires_all_objects_under_the_correct_owner(self):
        for name in PLAYERS:
            paths = component_inputs(name)
            self.assertEqual(objects(name, paths)[MJPEG], 3)
            for obj in MJPEG_OBJECTS:
                base = [path for path in paths if path != obj]
                for replacement in ([], [obj, obj], [obj.replace('/mjpeg/', '/other/')],
                                    [obj.replace(MJPEG, 'cgpui_media-avi')],
                                    [obj, obj.replace('0123abcd', '11223344')]):
                    with self.subTest(name=name, obj=obj, replacement=replacement):
                        with self.assertRaisesRegex(ValueError, name):
                            objects(name, base + replacement)

    def test_no_mjpeg_objects_in_other_programs_even_when_mispackaged(self):
        misplaced = [[obj.replace(MJPEG, 'cgpui_renderer')] for obj in MJPEG_OBJECTS]
        for name in targets(True)[1].keys() - set(PLAYERS):
            paths = component_inputs(name)
            self.assertNotIn(MJPEG, objects(name, paths))
            for extra in (MJPEG_OBJECTS, *misplaced, ['obj/cgpui_ui/0123abcd/__ws/src/media/mjpeg/other.o']):
                with self.subTest(name=name, extra=extra), self.assertRaisesRegex(ValueError, name):
                    objects(name, paths + extra)


if __name__ == '__main__':
    unittest.main()
