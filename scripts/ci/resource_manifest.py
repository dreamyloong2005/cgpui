"""Check an explicit application resource spec and report file sizes and hashes. No packaging."""
import argparse
import json
from pathlib import Path
import sys

from resource_tools.manifest import make_manifest, TARGETS


def unique_fields(pairs):
    result = {}
    for name, value in pairs:
        if name in result:
            raise ValueError(f'Duplicate JSON field: {name}')
        result[name] = value
    return result


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--spec', type=Path, required=True, help='UTF-8 schema-1 JSON specification')
    parser.add_argument('--root', type=Path, required=True, help='Local staging directory')
    parser.add_argument('--platform', choices=TARGETS, required=True)
    parser.add_argument('--backend', required=True, choices=('dx12', 'vulkan', 'metal'))
    parser.add_argument('--inventory', action='store_true',
                        help='Measurement only; record even resources without redistribution permission')
    parser.add_argument('--output', type=Path, help='Create a new UTF-8 file instead of writing stdout')
    args = parser.parse_args(argv)
    try:
        spec = json.loads(args.spec.read_text('utf-8-sig'), object_pairs_hook=unique_fields)
        result = make_manifest(spec, args.root, args.platform, args.backend, inventory=args.inventory)
        if args.output:
            target = args.output.resolve()
            if any((args.root / r.get('source', r['path'])).resolve() == target for r in spec['resources']):
                raise ValueError('Output must not be an input resource')
            with args.output.open('x', encoding='utf-8', newline='\n') as stream:
                json.dump(result, stream, indent=2, ensure_ascii=False)
                stream.write('\n')
        else:
            print(json.dumps(result, indent=2))
    except (OSError, ValueError, RuntimeError) as exc:
        print(f'Resource manifest failed: {exc}', file=sys.stderr)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
