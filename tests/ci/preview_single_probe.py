"""One real Progress window, with the same CG1 request mix as the two-window trial."""
import time
from types import SimpleNamespace

from preview_client import positive
from preview_identity import window_identity
from preview_jit_steps import apply
from preview_rebuild_probe import _act
from preview_reload_probe import TimedClient


def entry(text):
    """Modify the already instrumented temporary entry, never the host or its protocol."""
    child = '''    auto child = std::make_unique<lab::Progress>();
    child->pause_input(restore);
    child->set_percent(seed ? seed->b.percent : 75);
    if (seed && seed->b.slider) child->focus_slider_on_install();
    const auto b = cx.open_window(WindowOptions{}.title("CGPUI Preview B").size(400, 240),
                                  std::move(child)).runtime_id;'''
    changes = (
        (child, '    const auto b = cx.runtime.root_window_runtime_id();'),
        ('lab::Progress scene;', 'lab::Progress scene;\n  scene.set_percent(50);'),
        ('reload_trace::frame(frame, frame.window_runtime_id == b);',
         '''if (frame.window_runtime_id != b) return reload_trace::reject();
      reload_trace::frame(frame, false);'''),
    )
    for marker, replacement in changes:
        if text.count(marker) != 1:
            raise ValueError('Unexpected instrumented Progress entry')
        text = text.replace(marker, replacement)
    if 'open_window(' in text:
        raise ValueError('Single-window trial cannot open a child')
    return text


class SingleClient(TimedClient):
    """Both private host slots MUST identify the same root. Only a is addressable."""
    def __init__(self, child, system, backend):
        if system != 'win32':
            raise ValueError('Single-window trial requires Win32')
        super().__init__(child, system, backend)

    def _windows(self, data):
        schema, device = window_identity(data, self.system, self.backend, False, None)
        if data['a'] != data['b']:
            raise ValueError('Expected two references to one presented root')
        window, generation, _ = map(positive, data['a'].split(','))
        self.targets = {'a': (window, generation)}
        self.schema, self.device = schema, device

    def call(self, verb, alias='a', argument='', timeout_ms=3000, *, target=None):
        allowed = ('tree', 'act', 'reload') if self.targets else ('windows',)
        if verb not in allowed or alias != 'a' or target is not None:
            raise ValueError('Unexpected single-window request')
        reply = super().call(verb, alias, argument, timeout_ms)
        if verb == 'reload' and reply.fields['frame'] != reply.fields['other']:
            raise RuntimeError('Reload identified two different presented frames')
        return reply


def _trees(client, revision):
    # Two real round trips, not a duplicated result or a second logical slider.
    pair = [client.call('tree', 'a').fields for _ in range(2)]
    for fields in pair:
        if (int(fields['revision']) != revision or fields['percent'] != '50' or
                fields['focused'] != '1' or 'demo/slider' not in fields):
            raise RuntimeError('Lost single-window revision, slider value or focus')
    before = tuple(int(fields['frame']) for fields in pair)
    if before[1] < before[0]:
        raise RuntimeError('Single-window frame regressed')
    return before


def exercise(client, count, gap):
    run = SimpleNamespace(client=client)
    # Starting at 50 permits L/R/R/L for both policies without clamping.
    _act(run, 'a', 'right', 100)
    _act(run, 'a', 'left', 50)
    revision = 0
    for index in range(count):
        before = _trees(client, revision)
        if gap:
            time.sleep(gap / 1e6)
        step = 5 if index % 2 == 0 else 50
        revision = apply(client, step, before)
        _trees(client, revision)
        _trees(client, revision)
        _act(run, 'a', 'left', 50 - step)
        _act(run, 'a', 'right', 50)
        _act(run, 'a', 'right', 50 + step)
        _act(run, 'a', 'left', 50)
        _trees(client, revision)
