"""Explicit MSVC and GCC links must use a complete, correctly packaged still-image codec."""
from pathlib import Path
import unittest

from studio_elf_media_test import component_inputs
from studio_elf_test import fixture as elf_graph
from studio_image_codec_inputs import LEAF, RENDERER, codec_inputs
from studio_links_test import fixture as studio_graph
from studio_msvc_ninja_test import LINKER, TOOLS
from studio_stage_test import graph as windows_graph
from size_tools import image_codec_links, studio_links, svg_elf_graph, svg_stage
from size_tools.svg_targets import targets


def windows(raw):
    return studio_links.check_graph(raw)[0]


def elf(raw):
    return svg_elf_graph.parse(raw, '/out', '/sdk', 'release')[3]


def pair(suffix, owner=RENDERER):
    return ' '.join(codec_inputs(suffix, owner))


class ImageCodecLinkTests(unittest.TestCase):
    def test_extraction_moves_only_the_pair_and_preserves_every_other_owner(self):
        for suffix, raw, audit in [('obj', studio_graph(), windows), ('o', elf_graph(), elf)]:
            old = audit(raw)
            new = audit(raw.replace(pair(suffix), pair(suffix, LEAF)))
            self.assertEqual(old.keys(), new.keys())
            for name, row in old.items():
                self.assertNotIn(LEAF, row)
                self.assertEqual(new[name], row | {RENDERER: row[RENDERER] - 2, LEAF: 2})
        for name in targets(True)[1]:
            paths = component_inputs(name)
            extracted = [p for p in paths if p not in codec_inputs('o')] + codec_inputs('o', LEAF)
            self.assertEqual(svg_elf_graph.objects(name, extracted)[LEAF], 2, name)

    def test_reject_missing_repeated_split_and_disguised_objects_in_either_layout(self):
        for suffix, raw, audit in [('obj', studio_graph(), windows), ('o', elf_graph(), elf)]:
            for owner in (RENDERER, LEAF):
                a, b = codec_inputs(suffix, owner)
                first, second = codec_inputs(suffix, LEAF if owner == RENDERER else RENDERER)
                wrong_hash = b.replace(b.split('/')[2], 'aaaaaaaa')
                for changed in [[], [a], [b], [a, a], [a, b, b], [a, second], [first, b],
                                [a, b, first, second], [a, b, first], [a, wrong_hash],
                                [p.replace('__ws/src/renderer', '__ext/5c59eb10') for p in (a, b)],
                                [a, b.replace('/renderer/', '/core/')],
                                [a.replace(owner, 'cgpui_ui'), b.replace(owner, 'cgpui_ui')],
                                [a, b, a.replace(owner, 'cgpui_ui').replace('image_decode', 'IMAGE_DECODE')],
                                [a, b, codec_inputs(suffix, LEAF)[0].replace('image_decode_stb', 'unrelated')]]:
                    with self.subTest(suffix=suffix, owner=owner, changed=changed), self.assertRaises(ValueError):
                        audit(raw.replace(pair(suffix), ' '.join(changed)))

    def test_one_graph_cannot_mix_consumer_layouts(self):
        for suffix, raw, audit in [('obj', studio_graph(), windows), ('o', elf_graph(), elf)]:
            with self.subTest(suffix=suffix), self.assertRaisesRegex(ValueError, 'codec'):
                audit(raw.replace(pair(suffix), pair(suffix, LEAF), 1))
        raw = windows_graph()
        old, leaf = pair('obj'), pair('obj', LEAF)
        edges = svg_stage.probe_edges(raw.replace(old, leaf), True)
        self.assertEqual([e.owners[LEAF] for e in edges.values()], [2] * 14)
        # The probes agree with each other but not with the eleven examples.
        with self.assertRaisesRegex(ValueError, 'codec'):
            svg_stage.probe_edges(leaf.join(raw.rsplit(old, 3)), True)

    def test_configure_only_links_are_checked_before_any_measurement(self):
        raw = TOOLS + studio_graph()
        start, end = raw.index('build bin/component-lab/'), raw.index('build bin/example-dock/')
        raw = raw[:start] + raw[end:]
        old, leaf = pair('obj'), pair('obj', LEAF)
        edges = svg_stage.configured_edges(raw.replace(old, leaf), profile='release', linker=LINKER)
        self.assertEqual([e.owners[LEAF] for e in edges.values()], [2] * 10)
        with self.assertRaisesRegex(ValueError, 'codec'):
            svg_stage.configured_edges(raw.replace(old, leaf, 1), profile='release', linker=LINKER)

    def test_one_codec_instance_across_msvc_links(self):
        for owner in (RENDERER, LEAF):
            old = pair('obj', owner)
            other = old.replace(old.split('/')[2], 'aaaaaaaa')
            raw = windows_graph().replace(pair('obj'), old)
            # Moving a complete pair together is valid only when all links agree.
            self.assertEqual(len(svg_stage.probe_edges(raw.replace(old, other), True)), 14)
            self.assertEqual(windows(raw.replace(old, ' '.join(reversed(old.split())), 1)), windows(raw))
            with self.subTest(owner=owner), self.assertRaisesRegex(ValueError, 'codec'):
                windows(raw.replace(old, other, 1))
            with self.subTest(owner=owner), self.assertRaisesRegex(ValueError, 'codec'):
                svg_stage.probe_edges(other.join(raw.rsplit(old, 3)), True)

    def test_shared_policy_is_pure_and_does_not_relax_common_owners(self):
        policy = Path(image_codec_links.__file__).read_text(encoding='utf-8')
        self.assertLessEqual(len(policy.splitlines()), 65)
        for forbidden in ('subprocess', 'import os', 'import sys', 'import studio_links', 'import svg_elf_graph'):
            self.assertNotIn(forbidden, policy)
        self.assertNotIn(LEAF, studio_links.COMMON)
        self.assertNotIn(LEAF, svg_elf_graph.OWNERS)


if __name__ == '__main__':
    unittest.main()
