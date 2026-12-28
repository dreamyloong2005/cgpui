"""The fixed Progress source and edits used by the H2 comparison."""
from hashlib import sha256
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RED = 'float4 tint(float4 c) { return float4(1,0,0,1); }\n'
BROKEN = 'float4 tint(float4 c) { return c + ; }\n'
FIXED = 'float4 tint(float4 c) { return c; }\n'


def theme(gap):
    return json.dumps(dict(schema=1, scene='progress', theme={'spacing': {'demo.gap': gap}})).encode('utf-8')


def check_edit(pending, current, step, color, prior):
    """A diagnostic-only publication cannot prove which theme the watcher attempted."""
    if (current.error or current != pending or current.config != theme(8 if step == 4 else 20)
            or set(current.files) != {Path('progress.slang'), Path('color.slang')}
            or current.files[Path('color.slang')].replace(b'\r\n', b'\n') != color.encode('utf-8')):
        raise ValueError(f'Unexpected H2 inputs at r{step}')
    if prior and sha256(current.files[Path('progress.slang')]).hexdigest() != prior['dependencies']['progress.slang']:
        raise ValueError('Changed H2 entry during rollback')


def edit(folder, step, reject_target=False):
    source = folder / 'color.slang'
    live = folder / 'progress.live.json'
    if step in (1, 3, 4):
        live.write_bytes(theme(8 if step == 3 else 20))
    if step == 2:
        source.write_text(RED, encoding='utf-8')
    if step == 3 and not reject_target:
        source.write_text(BROKEN, encoding='utf-8')
    if step == 4:
        source.write_text(FIXED, encoding='utf-8')


def prepare(folder):
    source = folder / 'progress.slang'
    original = (ROOT / 'examples/component_lab/effects/progress.slang').read_text(encoding='utf-8')
    source.write_text('#include "color.slang"\n' + original.replace('params.v[1]', 'tint(params.v[1])'),
                      encoding='utf-8')
    (folder / 'color.slang').write_text(FIXED, encoding='utf-8')
    return source
