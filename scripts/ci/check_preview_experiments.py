"""Inspect built desktop payloads for I2/I4/H5 markers. Does not build or run them."""
import argparse
from pathlib import Path
import sys

EDITOR = (b'Edit   F4', b'Live parameters', b'Diff sent to stdout')
GRID = (b'Select a grid to inspect tracks.', b'Grid pixel mismatch at ')
FLEX = (b'Select a flex container to inspect lines.', b'Flex layout   /   Logical px', b'Flex pixel mismatch at ')
OPERATION = (b'cgpui_progress_abi', b'cgpui_progress_revision', b'cgpui_progress_next')
PROGRAMS = {
    'component-lab/lab_empty': (),
    'component-lab/lab_button': (),
    'component-lab/component_lab': (),
    'component-lab/lab_effect': (),
    'example-inspection/lab_inspection': (),
    'inspector/lab_preview': (),
    'inspector/lab_inspector': EDITOR + GRID + FLEX,
    'tests-replacement/lab_replacement_probe': OPERATION,
}
MODULES = {'windows': 'lab_progress_v2.dll', 'linux': 'liblab_progress_v2.so',
           'macos': 'liblab_progress_v2.dylib'}


def inventory(directory, platform):
    folder = Path(directory) / 'bin'
    suffix = '.exe' if platform == 'windows' else ''
    module = MODULES[platform]
    targets = {name + suffix: required for name, required in PROGRAMS.items()}
    targets['progress-logic/' + module] = OPERATION
    result = {}
    for name, required in targets.items():
        path = folder / name
        data = path.read_bytes()
        if not data:
            raise ValueError(f'Empty artifact: {name}')
        for marker in EDITOR + GRID + FLEX + OPERATION:
            if (marker in data) != (marker in required):
                raise ValueError(f'{name}: unexpected presence or absence of {marker!r}')
        if not name.startswith('progress-logic/') and (path.parent / module).exists():
            raise ValueError(f'Unexpected fixture staged beside {name}')
        result[name] = len(data)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--platform', choices=MODULES, required=True)
    parser.add_argument('directory', type=Path, help='Combined mcpp output directory containing bin/')
    args = parser.parse_args()
    try:
        for target, size in inventory(args.directory, args.platform).items():
            print(f'{target} bytes={size} markers=ok')
    except (OSError, ValueError) as error:
        print(f'Cannot verify experiment isolation: {error}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
