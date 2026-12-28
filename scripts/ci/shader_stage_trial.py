"""B3: measure exact external S3-S5 stage reuse without producing a shipping format."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys
import zlib

from shader_trial_inputs import read_input
from shader_trial_zip import archive


def measure(paths, *, target='dual', trimmed=None):
    if target not in ('dual', 'dx12', 'vulkan', 'metal') or (target in ('dx12', 'vulkan')) != (trimmed is not None):
        raise ValueError('Specify a trimmed directory for DX12 and Vulkan only')
    if not 1 <= len(paths) <= 32:
        raise ValueError('Expected 1..32 original programs')
    if len({p.name.casefold() for p in paths}) != len(paths):
        raise ValueError('Duplicate archive name')
    programs, files, shared = [], [], []
    seen, owners = set(), {}
    raw = duplicate = reusable = 0
    for number, path in enumerate(sorted(paths, key=lambda p: p.name), 1):
        if len(path.name.encode('utf-8')) > 255 or '\\' in path.name:
            raise ValueError('Invalid archive name')
        data, stages, receipt = read_input(path, target, trimmed)
        raw += len(data)
        if raw > 16 * 1024 * 1024:
            raise ValueError('Trial input exceeds 16 MiB')
        files.append(dict(name=path.name, bytes=len(data), sha256=sha256(data).hexdigest(),
                          receipt_sha256=receipt))
        refs = []
        for key, payload in stages:
            if payload in seen:
                duplicate += len(payload)
            seen.add(payload)
            # Hashes are for audit only; exact bytes and the complete binding
            # contract must agree. Group-size flags are not normalized away.
            owner = owners.setdefault((key, payload), number)
            if owner != number:
                reusable += len(payload)
                shared.append(dict(owner=files[owner - 1]['name'], user=path.name, slot=key[2],
                                   bytes=len(payload), sha256=sha256(payload).hexdigest()))
            refs.append(owner if owner != number else 0)
        programs.append((path.name, data, stages, refs))

    original, original_sha = archive(programs)
    control, control_sha = archive(programs, trial=True)
    trial, trial_sha = archive(programs, trial=True, reuse=True)
    return dict(kind='cgpui.shader-stage-trial', schema=1, target=target, files=files,
                raw_bytes=raw, duplicate_bytes=duplicate, reusable_bytes=reusable,
                excluded_bytes=duplicate - reusable, reused_stages=shared,
                compression='DEFLATE-9', zlib=zlib.ZLIB_RUNTIME_VERSION,
                zip_bytes=original, zip_sha256=original_sha, control_zip_bytes=control,
                control_zip_sha256=control_sha, trial_zip_bytes=trial, trial_zip_sha256=trial_sha,
                saved_zip_bytes=original - trial)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('paths', type=Path, nargs='+', help='original v1 or direct Metal v2 packages with receipts')
    parser.add_argument('--target', choices=('dual', 'dx12', 'vulkan', 'metal'), default='dual')
    parser.add_argument('--trimmed', type=Path, help='matching DX12/Vulkan v2 packages with original filenames')
    args = parser.parse_args(argv)
    try:
        report = measure(args.paths, target=args.target, trimmed=args.trimmed)
    except (OSError, ValueError) as error:
        print(f'Cannot measure Shader reuse: {error}', file=sys.stderr)
        return 2
    print(json.dumps(report, sort_keys=True))
    return 0


if __name__ == '__main__':
    sys.exit(main())
