"""Trim a trusted dual-backend v1 S3/S4/S5 shader package to one v2 backend."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
from struct import pack, unpack_from
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'ci'))
from offscreen_packages import COMPUTE_STAGES, FORMATS, MESH_STAGES, checksum, checked_program

TARGETS = {'dx12': 1, 'vulkan': 2}


def publish(destination, blob):
    destination.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=destination.parent) as folder:
        pending = Path(folder) / 'package.bin'
        if pending.write_bytes(blob) != len(blob):
            raise OSError('Incomplete shader package write')
        # A last-moment competing writer must win. Windows rename is exclusive;
        # POSIX rename would replace an existing destination, so link instead.
        if os.name == 'nt':
            os.rename(pending, destination)
        else:
            os.link(pending, destination)


def trim(source: Path, destination: Path, target: str):
    magic = FORMATS.get(source.suffix)
    # S1 must be repacked from source: its v2 targets have stricter stage contracts than v1.
    if magic not in (b'CGMP', b'CGCP', b'CGGM') or destination.suffix != source.suffix or target not in TARGETS:
        raise ValueError('Expected matching S3/S4/S5 package extensions and target dx12 or vulkan')
    if not source.is_file() or os.path.lexists(destination):
        raise ValueError('Expected a regular input package and a new destination path')
    compute = magic == b'CGCP'
    names = COMPUTE_STAGES if compute else MESH_STAGES
    header = 12 if compute else 8
    with source.open('rb') as stream:
        data, stages = checked_program(stream, source, magic)
    if data[4:8] != pack('<I', 1):
        raise ValueError(f'{source}: expected a dual-backend v1 package')
    target_id = TARGETS[target]
    blob = bytearray(magic + pack('<I', 2) + data[8:header] + pack('<I', target_id))
    kept = []
    for tag, name in enumerate(names, start=1):
        stage = stages[name]
        dxil = tag <= len(names) // 2
        if dxil != (target == 'dx12'):
            continue
        blob += pack('<III', tag, len(stage), checksum(stage)) + stage
        kept.append(dict(tag=tag, name=name, bytes=len(stage), sha256=sha256(stage).hexdigest()))
    report = dict(magic=magic.decode('ascii'), version=2, target=target, target_id=target_id,
                  source_bytes=len(data), source_sha256=sha256(data).hexdigest(),
                  target_bytes=len(blob), target_sha256=sha256(blob).hexdigest(), stages=kept)
    if compute:
        report['group_size'] = unpack_from('<I', data, 8)[0]
    publish(destination, blob)
    return report


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('--target', choices=TARGETS, required=True)
    parser.add_argument('-o', '--output', type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        report = trim(args.source, args.output, args.target)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    print(json.dumps(report))


if __name__ == '__main__':
    main()
