"""Adjacent Dock observations only. A cleared request need not have moved
the window; these counters cannot certify physical inputs or display changes."""

_STATES = ('minimized', 'maximized', 'fullscreen')


def validate_window(window, schema, system):
    if schema == 2:
        if 'display_state' in window or 'placement' in window:
            raise ValueError('Unexpected placement fields in legacy Dock trace')
        return
    if schema != 3 or 'display_state' not in window or 'placement' not in window:
        raise ValueError('Missing Dock placement fields')
    state, pending = window['display_state'], window['placement']
    if state not in (None, 'normal', *_STATES) or pending not in (None, 'fit', 'restore'):
        raise ValueError('Unknown Dock placement field')
    if (not window['active'] or system == 'wayland') and (state is not None or pending is not None):
        raise ValueError('Unexpected placement on an inactive or compositor-managed window')


class PlacementCounts:
    def __init__(self):
        self.previous = {}
        self.counts = dict(active_window_samples=0, unknown_state_samples=0, fit_samples=0, restore_samples=0,
                           non_normal_to_normal=0, pending_appeared=0, pending_cleared=0,
                           normal_return_with_clear=0, pending_final=0)

    def observe(self, windows):
        """Call once per live sample, not for the duplicate end marker."""
        current = {}
        counts = self.counts
        counts['pending_final'] = 0
        for w in windows:
            if not w['active']:
                continue
            key = (w['id'], w['runtime'])
            state, pending = w['display_state'], w['placement']
            current[key] = state, pending
            counts['active_window_samples'] += 1
            counts['unknown_state_samples'] += state is None
            counts['fit_samples'] += pending == 'fit'
            counts['restore_samples'] += pending == 'restore'
            counts['pending_final'] += pending is not None
            if key not in self.previous:
                continue
            old_state, old_pending = self.previous[key]
            returned = old_state in _STATES and state == 'normal'
            cleared = old_pending is not None and pending is None
            counts['non_normal_to_normal'] += returned
            counts['pending_appeared'] += old_pending is None and pending is not None
            counts['pending_cleared'] += cleared
            counts['normal_return_with_clear'] += returned and cleared
        # Never bridge a missing/inactive window or a replacement runtime.
        self.previous = current
