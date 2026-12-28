"""One list of trial members and final binaries for both PE and ELF links."""
from .studio_links import NAMES, package

PROBES = {'bitmap': 'lab_bitmap_window', 'svg': 'lab_svg_window'}
MEMBER = 'tests/performance/svg_windows'
STUDIO = 'lab_studio_probe'


def targets(studio, *, media=True):
    members = [MEMBER]
    outputs = {name: 'tests-svg-windows' for name in PROBES.values()}
    if studio:
        names = [name for name in NAMES if media or name != 'lab_media']
        members.extend(['tests/studio', 'examples/component_lab', *('examples/' + n[4:] for n in names[1:])])
        outputs.update({n: package(n) for n in names})
        outputs[STUDIO] = 'tests-studio'
    return members, outputs
