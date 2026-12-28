"""Correlate live main.cpp panel observations. No inference about the input device."""

if __package__:
    from .dock_manual_snapshot import active_windows, capture_context
else:
    from dock_manual_snapshot import active_windows, capture_context


_MAIN = 1


class _Sample:
    def __init__(self, snapshot, mismatch):
        active = active_windows(snapshot)
        owners = {key[0]: key for key in active}
        root = owners.get(_MAIN)
        self.main = (root, snapshot['generation']) if root else None
        self.owner = owners.get(snapshot['panel_window']) if root else None
        self.home = root is not None and self.owner == root
        context, source = capture_context(active, mismatch)
        self.preview = (snapshot['preview'] if context == 'dragging_with_capture' and source == self.owner
                        else None)
        self.windows = {(w['id'], w['runtime']) for w in snapshot['windows']}
        self.baseline = (snapshot['subscriptions'] if self.home and len(self.windows) == 1
                         and snapshot['records'] == 1 else None)
        window = active.get(self.owner)
        self.presented = bool(window and window['presented'])
        self.scale = window['scale'] if window else None
        self.undo = snapshot['undo']
        self.size = snapshot['document_bytes']

    def replaced(self, pair):
        return any(key != pair and (key[0] == pair[0] or key[1] == pair[1]) for key in self.windows)


class _Visit:
    def __init__(self, before, current):
        self.owner = current.owner
        self.baseline = before.baseline
        self.detach = before.preview == 0 and current.owner not in before.windows
        self.undo = before.undo is True
        self.size = before.size
        self.unknown = self.size is None
        self.changed = False
        self.anchor = None
        self.directions = set()
        self.segment = set()
        self.both = False

    def observe(self, sample):
        self.undo &= sample.undo is True
        self.unknown |= sample.size is None
        if sample.size is not None:
            if self.size is None:
                self.size = sample.size
            self.changed |= sample.size != self.size
        # Neither the returning main window nor an unpresented frame
        # supplies a new floating-window scale.
        if sample.home or not sample.presented:
            return
        if sample.scale is None:
            self.segment.clear()
        elif self.anchor is not None and self.anchor != sample.scale:
            direction = 'up' if sample.scale > self.anchor else 'down'
            self.directions.add(direction)
            self.segment.add(direction)
            self.both |= len(self.segment) == 2
        self.anchor = sample.scale

    def record_return(self, counts, before):
        counts['returned'] += 1
        for direction in self.directions:
            counts['scale_' + direction] += 1
        counts['both_directions'] += self.both
        counts['detach_preview'] += self.detach
        counts['main_preview'] += before.preview == _MAIN
        paired = self.detach and before.preview == _MAIN
        counts['paired_previews'] += paired
        counts['both_directions_with_previews'] += self.both and paired
        counts['undo_throughout'] += self.undo
        counts['document_unknown'] += self.unknown
        counts['bytes_changed'] += self.changed


class RoundTripCounts:
    """Keep only the last sample and at most one visit or pending baseline."""

    def __init__(self):
        self._before = self._visit = self._pending = None
        self._counts = dict(departures=0, interrupted=0, returned=0, scale_up=0, scale_down=0,
                            both_directions=0, detach_preview=0, main_preview=0, paired_previews=0,
                            both_directions_with_previews=0, undo_throughout=0, bytes_changed=0,
                            document_unknown=0, baseline_unavailable=0, baseline_on_return=0,
                            baseline_later=0, baseline_interrupted=0)

    def observe(self, snapshot, mismatch):
        current = _Sample(snapshot, mismatch)
        before, self._before = self._before, current
        if before is None:
            return
        same = current.main is not None and current.main == before.main
        counts = self._counts
        if self._pending is not None:
            if not same or not current.home or not current.windows <= before.windows:
                counts['baseline_interrupted'] += 1
            elif current.baseline == self._pending:
                counts['baseline_later'] += 1
            else:
                return
            self._pending = None

        if self._visit is None:
            if not (same and before.home and current.owner and not current.home):
                return
            if before.replaced(current.owner):
                return
            counts['departures'] += 1
            self._visit = _Visit(before, current)

        visit = self._visit
        if not same or (not current.home and current.owner != visit.owner) or current.replaced(visit.owner):
            counts['interrupted'] += 1
            self._visit = None
            return
        visit.observe(current)
        if not current.home:
            return
        # A return can retire its source immediately. Its absence is not a
        # capture release; only compare the main-window diagnostic baseline.
        visit.record_return(counts, before)
        self._visit = None
        if visit.baseline is None:
            counts['baseline_unavailable'] += 1
        elif not current.windows <= before.windows:
            counts['baseline_interrupted'] += 1
        elif current.baseline == visit.baseline:
            counts['baseline_on_return'] += 1
        else:
            self._pending = visit.baseline

    def summary(self):
        return dict(self._counts, floating_final=int(self._visit is not None),
                    baseline_pending_final=int(self._pending is not None))
