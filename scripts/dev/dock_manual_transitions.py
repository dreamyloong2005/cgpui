"""Optional schema 3 review counters. No display IDs, positions or physical verdicts."""

if __package__:
    from .dock_manual_recovery import RecoveryCounts
    from .dock_manual_snapshot import active_windows, capture_context
else:
    from dock_manual_recovery import RecoveryCounts
    from dock_manual_snapshot import active_windows, capture_context


class TransitionCounts:
    """Consume validated live samples only, never the repeated end record."""

    def __init__(self):
        self.scale = dict(adjacent_up=0, adjacent_down=0, after_gap_up=0, after_gap_down=0,
                          resumed_unchanged=0, interrupted_gaps=0)
        self.decreases = dict(dragging_with_capture=0, captured_only=0, idle=0, ambiguous=0)
        self.returns = dict(minimized=0, maximized=0, fullscreen=0)
        self._anchors = {}
        self._gaps = set()
        self._states = {}
        self._display_count = 0
        self._context = 'ambiguous'
        self._owner = None
        self._recovery = RecoveryCounts()

    def observe(self, snapshot, mismatch):
        valid = snapshot['layout_valid']
        active = active_windows(snapshot)
        displays = len(snapshot['displays'])
        decreased = 0 < displays < self._display_count
        if decreased:
            self.decreases[self._context if valid else 'ambiguous'] += 1
        self._recovery.observe(snapshot, active, displays != self._display_count,
                               self._owner if decreased and valid else None)
        self._display_count = displays
        self._context, self._owner = capture_context(active, mismatch)

        anchors, gaps, states = {}, set(), {}
        for key, window in active.items():
            state = states[key] = window['display_state']
            old = self._states.get(key)
            if state == 'normal' and old in self.returns:
                self.returns[old] += 1

            # Only explicit missing frames can separate known endpoints. A
            # presented frame with an invalid/unknown scale breaks the chain.
            before = self._anchors.get(key)
            if not window['presented']:
                if before is not None:
                    anchors[key] = before
                    gaps.add(key)
                continue
            scale = window['scale']
            if scale is None:
                continue
            anchors[key] = scale
            if before is not None:
                if scale != before:
                    kind = 'after_gap' if key in self._gaps else 'adjacent'
                    self.scale[kind + ('_up' if scale > before else '_down')] += 1
                elif key in self._gaps:
                    self.scale['resumed_unchanged'] += 1
        self.scale['interrupted_gaps'] += len(self._gaps - anchors.keys())
        self._anchors, self._gaps, self._states = anchors, gaps, states

    def summary(self):
        return dict(scale=dict(self.scale, open_gaps=len(self._gaps)),
                    display_decreases=self.decreases.copy(), post_decrease=self._recovery.summary(),
                    returns=self.returns.copy())
