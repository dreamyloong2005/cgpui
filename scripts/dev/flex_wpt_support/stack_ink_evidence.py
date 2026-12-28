"""Credit only full panel pairs, including both sides of a clipped stack."""


def _full(panel, group, prefix):
    if not isinstance(group, (list, tuple)) or len(group) != 2 or not isinstance(group[1], list):
        return False
    labels, count = [], 0
    for command in group[1]:
        if not isinstance(command, list) or len(command) not in (6, 11) or not isinstance(command[0], str):
            return False
        if command[0].isalpha():
            labels.append(command[0])
        else:
            count += 1 + int(command[0].startswith("#"))
    rects = panel.get(prefix+"rectangles")
    return bool(labels and panel.get(prefix+"glyph_runs") == labels and isinstance(rects, list) and len(rects) == count)


def complete(c, passed, digest_pair):
    panels, actual, controls = c.get("stack_ink"), c.get("actual"), c.get("control")
    if c.get("mode") == "list":
        controls = [controls]
    if not panels or not all(isinstance(v, list) and len(v) == len(panels)
                             for v in (panels, c.get("boxes"), actual, controls)):
        return False
    for panel, a, b in zip(panels, actual, controls, strict=True):
        if not digest_pair(panel, passed):
            return False
        if c.get("mode") == "clip":
            full = panel.get("unclipped")
            if not digest_pair(full, passed):
                return False
            for prefix in ("", "control_"):
                clips, labels = panel.get(prefix+"scissors"), full.get(prefix+"glyph_runs")
                if not (isinstance(clips, list) and isinstance(labels, list) and len(clips) == len(labels) and
                        panel.get(prefix+"glyph_runs") and all(isinstance(r, list) and len(r) == 4 for r in clips)):
                    return False
            if passed and panel["scissors"] != panel["control_scissors"]:
                return False
            panel = full
        if not _full(panel, a, "") or not _full(panel, b, "control_"):
            return False
    return True
