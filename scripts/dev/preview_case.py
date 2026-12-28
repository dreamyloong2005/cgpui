"""Shared live CG1 checks. Only registered code chooses commands and arguments."""
from hashlib import sha256

from preview_client import coordinates

DEFAULT_SLIDER = (100, 148, 200, 24)
NARROW_SLIDER = (136, 158, 128, 24)


class Stop(Exception):
    """Only fixed diagnostics or CG1 status words, never request/reply text."""


def require(ok, reason):
    if not ok:
        raise Stop(reason)


class ProgressCase:
    def __init__(self, client, report, previous):
        self.client, self.report, self.previous = client, report, previous
        self.steps = report['steps']
        self.revision = self.sequence = 0
        self.slider = DEFAULT_SLIDER
        fields = client.handshake.fields
        self.frames = {w: int(fields[w].split(',')[2]) for w in 'ab'}
        self.steps[0]['frames'] = self.frames.copy()
        self.bind('device', dict(software=fields['software'] == '1',
                                 adapter_sha256=sha256(bytes.fromhex(fields['adapter'])).hexdigest()))

    def bind(self, key, value):
        group = self.report['group']
        require(key not in group or group[key] == value, 'group-changed')
        group[key] = value
        require(key not in self.previous or self.previous[key] == value, 'different-group')

    def call(self, verb, window, argument='', *, expected_status='ok', **event):
        step = dict(id=self.client.number + 1, verb=verb, window=window, status='unconfirmed', **event)
        self.steps.append(step)
        reply = self.client.call(verb, window, argument, self.report['timeout_ms'])
        step['status'] = reply.status
        require(reply.status == expected_status, reply.status if reply.status != 'ok' else 'unexpected-acceptance')
        return reply

    def observe(self, verb, w, value, argument='', *, children=None, focused=None, **event):
        reply = self.call(verb, w, argument, **event)
        data, step = reply.fields, self.steps[-1]
        require(data.get('children') == children, 'unexpected-tree')
        if verb == 'act':
            require(int(data.get('dispatch', 0)) > self.sequence, 'unconfirmed-dispatch')
            self.sequence = int(data['dispatch'])
            step['event'] = dict(sequence=self.sequence, kind='keyboard_key', target=event['key'],
                                 consumed=True, cancelled=False)
        vw, vh = coordinates(data['viewport'], 2)
        dpi, = coordinates(data['dpi'], 1)
        swapped = children == 'demo/value:slider,demo/slider:number'
        slider = 'demo/value' if swapped else 'demo/slider'
        tree = dict(frame=int(data['frame']), revision=int(data['revision']), percent=int(data['percent']),
                    focused=data['focused'] == '1', viewport=[vw, vh], dpi=dpi, root=0,
                    bar=list(coordinates(data['demo/bar'], 4)), slider=list(coordinates(data[slider], 4)))
        if children:
            tree.update(children=children, editing=data['editing'] == '1',
                        controls=list(coordinates(data['demo/controls'], 4)))
            if swapped:
                tree['number_bounds'] = list(coordinates(data['demo/slider'], 4))
        step['tree'] = tree
        self.bind(w, dict(viewport=tree['viewport'], dpi=dpi))
        require((vw, vh) == (400, 240), 'viewport')
        require(tree['frame'] >= self.frames[w] + int(verb in ('act', 'capture')), 'stale-frame')
        self.frames[w] = tree['frame']
        require(tree['revision'] == self.revision, 'wrong-revision')
        if focused is None:
            focused = children is None and verb != 'tree'
        require(tree['focused'] == focused and not tree.get('editing'), 'slider-state')
        require(tree['percent'] == value, 'step-mismatch' if 'expected_percent' in event else 'slider-state')
        require(tree['bar'] == [150, 96, 100, 20], 'layout')
        if not children:
            require(tree['slider'] == list(self.slider), 'layout')
        if verb == 'capture':
            self.bind(w + '_image', dict(size=[int(data['width']), int(data['height'])], encoding=data['encoding']))
        return reply

    def start(self):
        self.observe('tree', 'a', 25)
        self.observe('tree', 'b', 75)
        self.observe('act', 'b', 25, 'demo/slider left trace', key='demo/slider', direction='left')
        self.observe('act', 'a', 75, 'demo/slider right trace', key='demo/slider', direction='right')

    def reload(self, patch, resource, *, slider=NARROW_SLIDER, repeat=False):
        change = self.call('reload', 'a', patch, resource=resource)
        revision = int(change.fields['revision'])
        updated = dict(a=int(change.fields['frame']), b=int(change.fields['other']))
        self.steps[-1].update(revision=revision, frames=updated)
        expected = self.revision if repeat else change.number
        require(revision == expected and all(updated[w] >= self.frames[w] + int(not repeat) for w in 'ab'),
                'reload-not-confirmed')
        self.revision, self.slider = revision, slider
        self.frames.update(updated)  # Later captures must not rewrite the reload receipt.

    def finish(self):
        latest = self.call('windows', None)
        frames = {w: int(latest.fields[w].split(',')[2]) for w in 'ab'}
        self.steps[-1]['frames'] = frames
        require(all(frames[w] >= self.frames[w] for w in 'ab'), 'stale-frame')
        require(self.previous.keys() <= self.report['group'].keys(), 'different-group')
