"""Compare the restricted paint model against a direct pixel oracle."""
from pathlib import Path
import random
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support.pixels import compare


def raster(rectangles, width, height):
    image = [[255, 255, 255]] * (width * height)
    for x, y, w, h, *rgb in rectangles:
        for row in range(max(0, y), min(height, y + h)):
            for col in range(max(0, x), min(width, x + w)):
                image[row * width + col] = rgb
    return image


class GridWptPixelsTest(unittest.TestCase):
    def test_white_backdrop_clipping_and_empty_rectangles(self):
        invisible = [[0, 0, 800, 600, 255, 255, 255], [2, 2, 0, 300, 1, 2, 3],
                     [1, -3, 40, 0, 1, 2, 3], [800, 599, 100, 100, 4, 5, 6],
                     [-20, 1, 20, 1, 2, 3, 4], [3, 600, 50, 50, 7, 8, 9]]
        self.assertEqual(compare(invisible, []), dict(
            status="passed", differing_pixels=0, first_difference=None))
        result = compare([[-4, -2, 1000, 1000, 0, 0, 0]], [])
        self.assertEqual(result["differing_pixels"], 800 * 600)
        self.assertEqual(result["first_difference"], dict(
            x=0, y=0, actual=[0, 0, 0], expected=[255, 255, 255]))

    def test_overpaint_multiple_channels_and_first_difference_in_row_order(self):
        background = [0, 0, 8, 7, 10, 20, 30]
        foreground = [[6, 1, 4, 5, 40, 50, 60], [7, 1, 1, 3, 10, 20, 30],
                      [-2, 2, 4, 8, 10, 20, 31]]
        self.assertEqual(compare([background, *foreground], [*foreground, background], 8, 7),
                         dict(status="failed", differing_pixels=17, first_difference=dict(
                             x=6, y=1, actual=[40, 50, 60], expected=[10, 20, 30])))

    def test_different_decompositions_integer_floats_and_extreme_clipping(self):
        a = [[-1.0, -1.0, 2147483647, 2147483647, 0.0, 128.0, 255.0]]
        b = [[0, 0, 200, 600, 0, 128, 255], [200, 0, 600, 600, 0, 128, 255]]
        self.assertEqual(compare(a, b)["status"], "passed")

    def test_reject_invalid_even_when_clipped_or_fully_covered(self):
        bad = [None, True, False, "1", 1.01, float("nan"), float("inf"),
               float("-inf"), 1 << 5000, -(1 << 5000), [], {}]
        for i in range(7):
            for value in bad + ([-1] if i >= 2 else []) + ([256] if i >= 4 else []):
                item = [999, 999, 1, 1, 3, 4, 5]
                item[i] = value
                with self.assertRaises(ValueError):
                    compare([], [item, [0, 0, 800, 600, 0, 0, 0]])
        for invalid in (None, "x", {}, [None], [[]], [[0] * 8], [[0] * 6], [[0] * 7] * 10001):
            with self.assertRaises(ValueError):
                compare(invalid, [])
        for dim in (0, -1, 16385, 1.1, True, "10", None, 1 << 5000):
            with self.assertRaises(ValueError):
                compare([], [], width=dim)
            with self.assertRaises(ValueError):
                compare([], [], height=dim)

    def test_random_paint_order_matches_direct_raster(self):
        rng = random.Random(923)
        for _ in range(120):
            width, height = rng.randint(1, 23), rng.randint(1, 18)

            def generate():
                return [[rng.randint(-5, 20), rng.randint(-7, 20),
                         rng.randint(0, 26), rng.randint(0, 21),
                         *[rng.randint(0, 255) for _ in range(3)]]
                        for _ in range(rng.randrange(16))]

            a, b = generate(), generate()
            actual, expected = raster(a, width, height), raster(b, width, height)
            delta = [i for i in range(width * height) if actual[i] != expected[i]]
            first = None
            if delta:
                i = delta[0]
                first = dict(x=i % width, y=i // width, actual=actual[i], expected=expected[i])
            self.assertEqual(compare(a, b, width, height), dict(
                status="failed" if delta else "passed", differing_pixels=len(delta),
                first_difference=first))


if __name__ == "__main__":
    unittest.main()
