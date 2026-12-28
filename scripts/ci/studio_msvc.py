"""Build Windows Release once, replay MSVC linker options and optionally exercise real windows."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess

from size_tools import studio_maps, studio_msvc_matrix as matrix, studio_msvc_runtime
from size_tools.build import ROOT
from size_tools.studio_msvc_files import save
from size_tools.svg_native import fixtures


def run(output, runtime=False):
    if os.name != 'nt':
        raise ValueError('Windows x64 developer shell required')
    root = output.parent.resolve(strict=True) / output.name
    if not root.is_relative_to(ROOT / 'build'):
        raise ValueError('Use a new directory under build/')
    linker = studio_maps.preflight(root)
    symbolizer = shutil.which('llvm-symbolizer.exe')
    if not symbolizer:
        raise ValueError('llvm-symbolizer.exe required for external PDB verification')
    if runtime:
        fixtures()  # Check explicit file paths and muted playback opt-in before building.
    root.mkdir()
    result = matrix.measure(root, linker, Path(symbolizer).resolve(strict=True))
    links_digest = save(root / 'links.json', result)
    for name, delta in result['comparison'].items():
        print(name, 'vs_release', delta['saving_vs_release'], 'equal', delta['same_release_image'],
              'ref_icf', delta['combined'], 'pdb_overhead', delta['pdb_image_overhead'], flush=True)
    if runtime:
        # Only launch artifacts from this invocation. A link-only report
        # survives a runtime failure but cannot be used to resume execution.
        programs = result['programs']
        matrix.check_files(root, programs)
        tests = studio_msvc_runtime.verify_runtime(root, programs)
        matrix.check_files(root, programs)
        if matrix.digest(root / 'links.json') != links_digest:
            raise ValueError('Changed link report during runtime checks')
        tests.update(schema='cgpui.studio.msvc-runtime.v1', links_sha256=links_digest)
        save(root / 'runtime.json', tests)
        print('Verified DX12 and Vulkan window scenarios')


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('output', type=Path)
    parser.add_argument('--runtime', action='store_true',
                        help='Open DX12/Vulkan windows with the Studio PDF and muted media fixtures')
    args = parser.parse_args(argv)
    try:
        run(args.output, args.runtime)
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
