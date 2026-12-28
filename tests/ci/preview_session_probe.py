"""Native, developer-launched CG1 regression. Never persist raw images or request data."""
from time import monotonic

from preview_client import Client, coordinates, decode
from preview_controls_probe import exercise_controls
from preview_pipes import Child


def require(condition, message):
    if not condition:
        raise ValueError(message)


def expect(client, verb, alias='a', arg='', *, code='ok', percent=None, revision=None, **options):
    r = client.call(verb, alias, arg, **options)
    require(r.status == code, f'{verb} {alias}: expected {code}, got {r.status}')
    if percent is not None:
        require(int(r.fields['percent']) == percent, 'Wrong slider value')
    if revision is not None:
        require(int(r.fields['revision']) == revision, 'Wrong resource revision')
    return r


def sample(client, alias, percent, revision, rgb, after):
    r = expect(client, 'capture', alias, percent=percent, revision=revision)
    data = r.fields
    require(int(data['frame']) > after, 'Readback did not produce a new frame')
    width, height = int(data['width']), int(data['height'])
    w, h = coordinates(data['viewport'], 2)
    x, y, bar_w, bar_h = coordinates(data['demo/bar'], 4)
    require((bar_w, bar_h) == (100, 20), 'Unexpected Progress bar')
    u, v = int((x + 60) * width / w), int((y + 10) * height / h)
    require(0 <= u < width and 0 <= v < height, 'Bar outside viewport')
    offset = (v * width + u) * 4
    rgba = r.pixels[offset:offset+4]
    require(all(abs(a-b) <= 2 for a, b in zip(rgba, (*rgb, 255))), 'Wrong readback color')
    return dict(window=alias, frame=int(data['frame']), revision=revision, rgba=list(rgba), size=[width, height])


def exercise(client, capture):
    a = expect(client, 'tree', percent=25, revision=0)
    b = expect(client, 'tree', 'b', percent=75, revision=0)
    for alias, tree in [('a', a), ('b', b)]:
        x, y, w, h = coordinates(tree.fields['demo/slider'], 4)
        expect(client, 'pick', alias, f'{int(x+w/2)} {int(y+h/2)}')
    expect(client, 'pick', arg='0 0', code='miss')
    expect(client, 'pick', arg='0 -1', code='argument')
    expect(client, 'act', arg='demo/bar right', code='action')
    window, generation = client.targets['a']
    expect(client, 'act', arg='demo/slider right', code='stale', target=(window, generation + 1))
    expect(client, 'tree', code='missing', target=(2**63, 1))
    expect(client, 'eval', code='operation')
    expect(client, 'wait', arg='1 90', timeout_ms=40, code='timeout')
    # Neither a bad protocol version nor replaying an earlier ID may mutate A.
    for ver, code in [('CG2', 'version'), ('CG1', 'replay')]:
        raw = f'{ver} 1 200 {window} {generation} act demo/slider right'
        reply = client.child.exchange(raw, 2)
        require(decode(*reply, 1, (window, generation), 'act', capture).status == code, 'Replay accepted')
    expect(client, 'tree', percent=25, revision=0)
    if not capture:
        expect(client, 'capture', code='denied')
    blue, green, red = (0, 0, 255), (0, 255, 0), (255, 0, 0)
    pixels = [sample(client, 'a', 25, 0, blue, int(a.fields['frame']))] if capture else []
    moved = expect(client, 'act', 'b', 'demo/slider left', percent=25)
    require(int(moved.fields['frame']) > int(b.fields['frame']) and moved.fields['focused'] == '1', 'Child focus')
    expect(client, 'tree', percent=25)
    primary = expect(client, 'act', arg='demo/slider right', percent=75)
    require(primary.fields['focused'] == '1', 'Missing root focus')
    expect(client, 'wait', arg=primary.fields['frame'] + ' 75', percent=75)
    before = int(primary.fields['frame'])
    if capture:
        pixels.append(sample(client, 'a', 75, 0, green, before))
        before = pixels[-1]['frame']
    change = ('{"schema":1,"scene":"progress","theme":{"spacing":{"demo.gap":20}},'
              '"parameters":{"fill":"#FF0000"},"layout":{"demo/slider":{"width":128,"action":"fine-adjust"},'
              '"demo/hint":{"visible":false}}}')
    expect(client, 'reload', 'b', change, code='denied')
    updated = expect(client, 'reload', arg=change)
    rev = updated.number
    require(int(updated.fields['revision']) == rev and int(updated.fields['frame']) > before
            and int(updated.fields['other']) > int(moved.fields['frame']), 'Both windows must advance')
    expect(client, 'reload', arg=change, revision=rev)
    bad = expect(client, 'reload', arg=change.replace('#FF0000', 'oops'), code='rejected', revision=rev)
    require(int(bad.fields['line']) == 1 and int(bad.fields['column']) > 0, 'Missing diagnostic')
    unregistered = change.replace('fine-adjust', 'other').replace('#FF0000', '#FFFFFF')
    expect(client, 'reload', arg=unregistered, code='rejected', revision=rev)
    kept = expect(client, 'tree', percent=75, revision=rev)
    other = expect(client, 'tree', 'b', percent=25, revision=rev)
    for original, current in [(a, kept), (b, other)]:
        x, y, w, h = coordinates(original.fields['demo/slider'], 4)
        now = coordinates(current.fields['demo/slider'], 4)
        require(current.fields['focused'] == '1' and w == 200 and now == (x+36, y+10, 128, h), 'State or layout lost')
    x, y, w, _ = coordinates(a.fields['demo/slider'], 4)
    expect(client, 'pick', arg=f'{int(x+10)} {int(y+15)}', code='miss')
    expect(client, 'pick', arg=f'{int(x+w/2)} {int(y+15)}')
    expect(client, 'act', 'b', 'demo/slider right', percent=30, revision=rev)
    expect(client, 'act', 'b', 'demo/slider left', percent=25, revision=rev)
    if capture:
        pixels.append(sample(client, 'a', 75, rev, red, int(updated.fields['frame'])))
        pixels.append(sample(client, 'b', 25, rev, blue, int(updated.fields['other'])))
    reset = expect(client, 'reload', arg='{"schema":1,"scene":"progress"}')
    restored = expect(client, 'tree', percent=75, revision=reset.number)
    require(restored.fields['demo/slider'] == a.fields['demo/slider'], 'Layout reset failed')
    expect(client, 'act', 'b', 'demo/slider right', percent=75, revision=reset.number)
    expect(client, 'act', 'b', 'demo/slider left', percent=25, revision=reset.number)
    if capture:
        pixels.append(sample(client, 'a', 75, reset.number, green, int(reset.fields['frame'])))
    expect(client, 'windows')
    return pixels, exercise_controls(client, expect, require)


def probe(exe, cwd, env, system, backend, capture):
    report = {}
    for granted in ([False, True] if capture else [False]):
        with Child([exe], cwd=cwd, env=env, capture=granted) as child:
            start = monotonic()
            client = Client(child, system, backend, granted)
            handshake = round((monotonic() - start)*1000, 3)
            info = client.handshake.fields
            device = dict(system=system, backend=backend, adapter=bytes.fromhex(info['adapter']).decode(),
                          software=info['software'] == '1')
            if report:
                require(report['device'] == device, 'Different adapters')
            report['device'] = device
            pixels, slider = exercise(client, granted)
            start = monotonic()
            disconnect_ms = child.finish()
            report['granted' if granted else 'default'] = dict(
                controls=dict(steps=['row', 'column', 'swap', 'slider', 'empty', 'reset'],
                              editor_capture='denied', slider_capture='ok' if granted else 'denied'),
                last_request=client.number, samples=pixels, slider_sample=slider, eof=True, pipe_eof_ms=disconnect_ms,
                handshake_ms=handshake, exit_ms=round((monotonic() - start)*1000, 3),
                stale='refused', replay='refused',
                wait_timeout='confirmed', child_percent=25, root_percent=75, reload='applied/rejected/reset',
                slider_widths=[200, 128, 200], child_steps=[50, 5, 50], old_hit='miss')
    return dict(**report, physical='unverified', input='TestContext', protocol='CG1')
