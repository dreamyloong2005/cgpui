"""Solid paint coverage at 1x DPI, without rendering or browser dependencies."""
from math import inf, nan
from pathlib import Path
import random
import struct
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import pixels
from grid_wpt_support.sampling import coverage, sample

GREEN = [0, 128, 0]
RED = [255, 0, 0]


def f32(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


class SolidSamplingTest(unittest.TestCase):
    def test_constant_texture_uses_quad_edges_without_rounding_width(self):
        box = dict(image_width=3, image_height=1, image_r=0, image_g=128, image_b=0)
        case = dict(context={}, children=[box])
        paints = [[.4, 0, 2.2, 1, *GREEN]]
        self.assertEqual(coverage(case, paints), [[0, 0, 3, 1, *GREEN]])
        for asset in (dict(box, image_texels=True), {"image_width": 3}, dict(box, border_right=1)):
            self.assertIs(coverage(dict(case, children=[asset]), paints), paints)

    def test_edges_are_sampled_not_extent_rounded(self):
        paints = [[.4, -.6, .2, 1.2, *GREEN], [.6, .6, .8, .8, *RED],
                  [-1.2, -2.3, 2.8, 2.9, *GREEN]]
        self.assertEqual(sample(paints), [[0, -1, 1, 2, *GREEN], [1, 1, 0, 0, *RED],
                                          [-1, -2, 3, 3, *GREEN]])
        self.assertEqual(paints[0][:4], [.4, -.6, .2, 1.2])

    def test_adjacent_tiles_and_a_missing_pixel(self):
        # Three absolute thirds and 99 flexible columns both cover all 100
        # centers. A one-pixel hole must expose the red underpainting.
        for count in (3, 99):
            step = f32(100 / count)
            items = [[f32(i * step), 0, step, 100, *GREEN] for i in range(count)]
            scene = [[0, 0, 100, 100, *RED], *items]
            expected = [[0, 0, 100, 100, *GREEN]]
            self.assertEqual(pixels.compare(sample(scene), expected)["status"], "passed")
            scene.append([51, 12, 1, 1, *RED])
            diff = pixels.compare(sample(scene), expected)
            self.assertEqual(diff["differing_pixels"], 1)
            self.assertEqual(diff["first_difference"], dict(x=51, y=12, actual=RED, expected=GREEN))
            scene.pop()
            scene[-1][2] -= 1
            diff = pixels.compare(sample(scene), expected)
            self.assertEqual(diff["differing_pixels"], 100)
            self.assertEqual(diff["first_difference"], dict(x=99, y=0, actual=RED, expected=GREEN))

    def test_ambiguous_centers_rejected_on_all_edges(self):
        for delta in (0, -1 / 256, 1 / 256, -.001, .001):
            edge = .5 + delta
            for rect in ([edge, 0, 1, 1], [0, -edge, 1, 1],
                         [.25, 0, edge - .25, 1], [0, -.25, 1, edge + .25]):
                with self.assertRaisesRegex(ValueError, "^fractional paint"):
                    sample([[*rect, *GREEN]])
        # Float32 addition rounds the far edge onto the guard boundary.
        with self.assertRaisesRegex(ValueError, "^fractional paint"):
            sample([[256, 0, .503907, 1, *GREEN]])

    def test_does_not_hide_integer_loss_or_invalid_input(self):
        with self.assertRaises(ValueError):
            sample([[-16777216, 0, 16777217, 1, *RED]])
        with self.assertRaisesRegex(ValueError, "^invalid RGB byte"):
            sample([[.5, 0, 1, 1, *RED], [0, 0, 1, 1, 0, 256, 0]])
        for bad in (None, {}, True, [None], [[1, 2, 3]], [[0] * 7] * 10001):
            with self.assertRaises(ValueError):
                sample(bad)
        for i in range(7):
            for bad in (nan, inf, -inf, True, "10", 1 << 5000):
                rect = [0, 0, 1, 1, *RED]
                rect[i] = bad
                with self.assertRaises(ValueError):
                    sample([rect])
        for rect in ([0, 0, -1, 2, *GREEN], [0, 0, 1, 1, 0, 0, .4], [0, 0, 1, 1, 0, 256, 0]):
            with self.assertRaises(ValueError):
                sample([rect])

    def test_random_intervals_against_center_membership(self):
        rng = random.Random(287)
        for _ in range(300):
            a = rng.randint(-100, 100) / 13
            b = rng.randint(0, 100) / 13
            x, _, width, *_ = sample([[a, 0, b, 1, *GREEN]])[0]
            covered = [i for i in range(-10, 20) if f32(a) <= i + .5 < f32(f32(a) + f32(b))]
            self.assertEqual(list(range(x, x + width)), covered)


if __name__ == "__main__":
    unittest.main()
