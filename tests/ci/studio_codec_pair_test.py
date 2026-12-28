"""The still decoder may move; neither unrelated inputs nor their order may change."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from studio_image_codec_inputs import LEAF, RENDERER, codec_inputs
from studio_pe_test import image as pe_image
import studio_codec_compare as compare
from size_tools import studio_codec_pair as pair
from size_tools.studio_links import Link

FIRST = 'obj/cgpui_ui/aaaaaaaa/__ws/src/ui/a.obj'
SECOND = 'obj/cgpui_ui/aaaaaaaa/__ws/src/ui/b.obj'
LIBS = ['a.lib', 'b.lib', 'a.lib']
BASE = [FIRST, *codec_inputs('obj'), SECOND]
SPLIT = [FIRST, SECOND, *codec_inputs('obj', LEAF)]


def edge(objects, libs=LIBS):
    return {'app': Link(objects, libs, {})}


def commands(owner):
    root = Path.cwd() / owner
    build = root / 'target' / owner
    rows = []
    for obj in (BASE if owner == RENDERER else SPLIT):
        out = build / obj
        src = root / Path(obj.split('__ws/')[1]).with_suffix('.cpp')
        flags = ['cl.exe', '/MT', '/O2', '-I' + str(root / 'include')]
        if owner == LEAF:
            flags.append('-I' + str(root / 'packages/image-codec/../../include'))
        elif obj in codec_inputs('obj'):
            for vendor in ('lunasvg', 'plutovg'):
                flags.extend(['-I' + str(root / f'third_party/{vendor}/include'), f'-D{vendor.upper()}_BUILD_STATIC'])
        args = [*flags, '/ifcSearchDir', str(build / 'ifc.cache'), '-c', str(src), '-o', str(out)]
        rows.append(dict(arguments=args, output=str(out), file=str(src), directory=str(build)))
    return root, rows


class Pair(unittest.TestCase):
    def test_only_the_two_image_objects_can_change_position(self):
        report = pair.links(edge(BASE), edge(SPLIT))
        self.assertEqual(report['app'], dict(objects=4, embedded=[1, 2], split=[2, 3]))
        restored = pair.restore_order(SPLIT, report['app'])
        self.assertEqual(restored, [FIRST, *codec_inputs('obj', LEAF), SECOND])
        self.assertEqual(SPLIT, [FIRST, SECOND, *codec_inputs('obj', LEAF)])
        for changed in (edge(BASE), edge(SPLIT, LIBS[:-1]), edge(SPLIT, ['b.lib', 'a.lib', 'a.lib']),
                        edge([SECOND, FIRST, *SPLIT[2:]]), edge(SPLIT + [FIRST]), edge(SPLIT[:-1])):
            with self.subTest(changed=changed), self.assertRaises(ValueError):
                pair.links(edge(BASE), changed)

    def test_only_codec_loses_svg_options(self):
        a, b = commands(RENDERER), commands(LEAF)
        pair.compilations(a, b)
        for index, flag in [(0, '/Gw'), (2, '-DLUNASVG_BUILD_STATIC'), (2, '-Ioutside')]:
            changed = commands(LEAF)
            changed[1][index]['arguments'].insert(2, flag)
            with self.subTest(index=index, flag=flag), self.assertRaises(ValueError):
                pair.compilations(a, changed)
        b[1][1]['file'] = b[1][0]['file']
        with self.assertRaises(ValueError):
            pair.compilations(a, b)

    def test_non_manifest_changes_fail(self):
        files = {p: 'base' for p in pair.MANIFESTS if 'image-codec/' not in p}
        candidate = {p: 'split' for p in pair.MANIFESTS}
        pair.sources(files, candidate)
        for changed in (dict(candidate, other='extra'), files, {**candidate, 'mcpp.toml': 'base'}):
            with self.assertRaises(ValueError):
                pair.sources(files, changed)

    def test_reordered_control_is_distinct_from_the_new_binary(self):
        def image(size, stamp, dll='kernel32.dll'):
            pe = dict(direct_imports=[dll], sections=[dict(name='.text', file_bytes=size - 1)], other_file_bytes=1)
            return dict(exe_bytes=size, normalized_pe_sha256=stamp, exe_zip_bytes=size - 2,
                        normalized_zip_bytes=size - 3, pe=pe)
        a, b, control = image(16, 'a'), image(20, 'b'), image(16, 'a')
        result = pair.delta(a, b, control)
        self.assertEqual(result['exe_delta_bytes'], 4)
        self.assertEqual(result['reordered_delta_bytes'], 0)
        self.assertTrue(result['reordered_matches_embedded'])
        self.assertFalse(result['same_normalized_pe'])
        for changed in ((a, image(20, 'b', 'other.dll'), control), (a, b, image(16, 'a', 'extra.dll'))):
            with self.assertRaises(ValueError):
                pair.delta(*changed)

    def test_verify_actual_replay_before_reordering(self):
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        (root / 'control').mkdir()
        exe = root / 'bin/owner/app.exe'
        exe.parent.mkdir(parents=True)
        exe.write_bytes(pe_image(7))
        run = compare.Trial({'build': {'programs': {'app': compare.digest(exe)}}}, {}, (), root, edge(SPLIT))
        positions = pair.links(edge(BASE), run.edges)['app']

        def replay(tool, directory, scratch, name, objects, libraries):
            self.assertEqual(objects, SPLIT if scratch == root else [FIRST, *codec_inputs('obj', LEAF), SECOND])
            path = scratch / (name + '.exe')
            path.write_bytes(pe_image(9))
            path.with_suffix('.map').write_bytes(b'map')
            return path

        with patch.object(compare.studio_maps, 'relink', side_effect=replay) as link, \
                patch.object(compare.windows, 'inspect', return_value={}):
            compare.measure(root, 'link', 'app', 'owner', run, positions)
            self.assertEqual(link.call_count, 2)
            exe.write_bytes(pe_image(11))
            with self.assertRaisesRegex(ValueError, 'Changed Release program'):
                compare.measure(root, 'link', 'app', 'owner', run, positions)
            self.assertEqual(link.call_count, 2)


if __name__ == '__main__':
    unittest.main()
