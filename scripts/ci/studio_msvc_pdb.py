"""Check Windows desktop source-line recovery from a separate, verified /Z7 build."""
import subprocess

from size_tools import studio_msvc_debug_links as links, studio_msvc_debug_trial as common
from size_tools.studio_msvc_compare import PACKAGE
from size_tools.studio_msvc_files import save


def run(trial, compiled, output, profiles_sha, build_sha, *, scratch_build=None):
    with common.verified(trial, compiled, output, profiles_sha, build_sha, scratch_build) as ctx:
        programs, deltas = links.measure(ctx.matched, ctx.source, ctx.folder, ctx.linker, ctx.tool)
    links.verify(ctx.folder, programs, ctx.source)
    report = dict(ctx.evidence, schema='cgpui.studio.msvc-source-lines.v1',
                  programs=programs, deltas=deltas, package=PACKAGE,
                  scope='Offline MAP addresses, not crash or runtime evidence')
    return save(ctx.folder / 'source-lines.json', report)


def main(argv=None):
    parser = common.parser(__doc__)
    args = parser.parse_args(argv)
    try:
        print('source-lines.json', run(args.trial, args.compiled, args.output, args.profiles_sha256,
                                       args.build_sha256, scratch_build=args.scratch_build))
    except (KeyError, TypeError, OSError, ValueError, subprocess.SubprocessError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
