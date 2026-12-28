"""Track one capture source after an observed display count decrease."""

_SIGNALS = ('captured', 'dragging', 'platform_capture')


def _topology(displays):
    # Match Desktop::ordered_displays; equal geometry can occur more than once.
    return sorted((*d['work'], d['units'], d['scale']) for d in displays)


class RecoveryCounts:
    """One outcome per eligible decrease, plus overlapping residual sample counts."""

    def __init__(self):
        self._source = None
        self._outputs = None
        self._preview_cleared = False
        self._cleared = set()
        self._counts = dict(clear_on_decrease=0, clear_later=0, platform_unknown_on_decrease=0,
                            platform_unknown_later=0, interrupted=0, display_count_changed=0,
                            input_changed=0, captured_samples=0, dragging_samples=0,
                            platform_capture_samples=0, preview_samples=0)

    def _finish(self, outcome):
        self._counts[outcome] += 1
        self._source = None
        self._outputs = None
        self._preview_cleared = False
        self._cleared.clear()

    def observe(self, snapshot, active, count_changed, new_source):
        # A further decrease may end one observation and start another.
        if self._source is not None and count_changed:
            self._finish('display_count_changed' if snapshot['displays'] else 'interrupted')
        if new_source is not None:
            self._source = new_source
            self._outputs = _topology(snapshot['displays'])
        if self._source is None:
            return

        # The caller omits inactive windows and invalid layouts from active.
        source = active.get(self._source)
        if source is None or (new_source is None and _topology(snapshot['displays']) != self._outputs):
            self._finish('interrupted')
            return
        # Don't credit a later unrelated release, even on the original window.
        other_input = any(any(w[k] for k in _SIGNALS) for key, w in active.items() if key != self._source)
        preview = snapshot['preview'] is not None
        if other_input or any(source[k] for k in self._cleared) or (preview and self._preview_cleared):
            self._finish('input_changed')
            return

        # A platform flag can lag the application flag. Unknown is neither
        # positive capture nor evidence of release. Preview 0 means detach.
        self._preview_cleared |= not preview
        self._counts['preview_samples'] += preview
        for k in _SIGNALS:
            self._counts[k + '_samples'] += source[k] is True
            if source[k] is False:
                self._cleared.add(k)
        if preview or any(source[k] for k in _SIGNALS):
            return
        unknown = any(w['platform_capture'] is None for w in active.values())
        timing = 'on_decrease' if new_source is not None else 'later'
        self._finish(('platform_unknown_' if unknown else 'clear_') + timing)

    def summary(self):
        return dict(self._counts, pending_final=int(self._source is not None))
