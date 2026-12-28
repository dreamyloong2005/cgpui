"""Opt in to a controlled exception in a newly compiled private x64 Dock probe."""
import subprocess

from size_tools import studio_msvc_crash_frames as frames, studio_msvc_crash_link as link
from size_tools import studio_msvc_crash_run as probe, studio_msvc_debug_trial as common
from size_tools.studio_msvc_bundle import restored
from size_tools.studio_msvc_files import read, save
from size_tools.studio_msvc_symbols import isolated


def run(trial, compiled, output, profiles_sha, build_sha, *, controlled_exception=False, scratch_build=None):
    if controlled_exception is not True:
        raise ValueError('This dedicated probe requires --controlled-exception')
    with common.verified(trial, compiled, output, profiles_sha, build_sha, scratch_build) as ctx:
        facts, mapping = link.prepare(ctx)
        print('Running only the private headless Dock probe, including one controlled exception', flush=True)
        controls, rvas = probe.observe(ctx.folder, facts['exe_sha256'], enabled=controlled_exception)
        with restored(ctx.folder, probe.NAME, facts['archives']) as (exe, image, pdb):
            samples = frames.locate(image, mapping, rvas)
            identity, rows = isolated(ctx.tool, exe, image, pdb, samples, options=('--no-inlines',))
        if (identity['sha256'] != facts['pdb_sha256'] or not identity['missing_rejected']
                or any(identity[k] != v for k, v in facts['identity'].items())
                or identity.pop('public_rvas') != samples):
            raise ValueError('Unexpected external probe symbols')
        resolved = frames.check_lines(ctx.source, ctx.folder / 'workspace/probe',
                                      list(zip(samples.values(), rows, strict=True)))
    link.verify(ctx, facts)
    for item in controls:
        if read(ctx.folder / (item['case'] + '.stdout')) != item['stdout'].encode('ascii'):
            raise ValueError('Changed probe output')
    report = dict(ctx.evidence, schema='cgpui.studio.msvc-controlled-exception.v1',
                  probe=facts, cases=controls, return_rvas=rvas, call_rvas=samples, symbols=identity,
                  frames=resolved, scope='Private Dock probe; not a production crash, GUI or device trial')
    return save(ctx.folder / 'controlled-exception.json', report)


def main(argv=None):
    parser = common.parser(__doc__)
    parser.add_argument(probe.ARM, required=True, action='store_true',
                        help='run a single deliberate exception in the isolated probe')
    args = parser.parse_args(argv)
    try:
        print('controlled-exception.json', run(args.trial, args.compiled, args.output, args.profiles_sha256,
                                               args.build_sha256, controlled_exception=args.controlled_exception,
                                               scratch_build=args.scratch_build))
    except (KeyError, TypeError, OSError, ValueError, subprocess.SubprocessError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
