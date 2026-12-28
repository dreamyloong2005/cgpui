"""Bounded exact partitions for solid fills mixed with native glyph masks."""
from dataclasses import dataclass


@dataclass(frozen=True)
class Partition:
    x: int
    y: int
    name: str
    difference: str

    def cells(self, rectangles):
        if not self.name:
            return rectangles
        # Require exact boundaries only on partitioned axes. A horizontal
        # partition leaves fractional font heights to the same guarded 1x
        # sampling as PIXELS, which still rejects ambiguous vertical edges.
        # Native mask samples are replicated, never resampled.
        cells = [[x*self.x, y*self.y, w*self.x, h*self.y, *ink]
                 for x, y, w, h, *ink in rectangles]
        axes = (self.x, self.y, self.x, self.y)
        if any(scale > 1 and not float(rect[i]).is_integer()
               for rect in cells for i, scale in enumerate(axes)):
            raise ValueError("fractional paint outside " + self.name + " partition")
        return cells


PIXELS = Partition(1, 1, "", "differing_pixels")
HALVES = Partition(2, 2, "half-pixel", "differing_half_pixel_cells")
EIGHTHS = Partition(8, 1, "horizontal 1/8-pixel", "differing_eighth_pixel_cells")


def render_pair(render, case, value, target, reference):
    """Use one common partition; a mismatch never triggers a retry."""
    for scale in (PIXELS, HALVES, EIGHTHS):
        try:
            return scale, render(case, value, scale), render(target, reference, scale)
        except ValueError as error:
            if scale == EIGHTHS or not str(error).startswith("fractional paint "):
                raise
