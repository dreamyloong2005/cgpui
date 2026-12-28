"""Paint the separate float/BFC and normal-block/table reference descriptions."""
from . import floats_ink_source, self_ink_stream, self_ink_text


def context(test, control):
    source = floats_ink_source.describe(test.roots)
    target = []
    if control is not None:
        left, right = control.roots
        line, = right["children"]
        for i, node in enumerate((left, right, line), 1):
            target.append(dict(floats_ink_source.item(node), index=i, style=node["style"]))
    return dict(surface=dict(floats=[source]), floats_controls=[target])


def columns(colors, expected):
    source = [[dict(fill=rgb, edge=-1) for rgb in panel] for panel in colors]
    controls = [[dict(fill=r[4], edge=-1, index=i) for i, r in enumerate(panel) if r[4] is not None]
                for panel in expected]
    return dict(surface=dict(floats=source), floats_controls=controls)


def paint(cells, frames, probes):
    words = (g for cell in cells if cell.get("text")
             for g in self_ink_text.labels(cell, frames[cell["index"]], probes, None))
    return self_ink_stream.reference(cells, frames, words, 0, 0)
