"""Adapt crash triggers, not final screenshots, and name missing native hosts."""
from .crash_boxes import request
from . import crash_edit, crash_fragmented, crash_frames, crash_media
from .crash_gutters import GutterSource
from .crash_controls import Controls, CONTROLS
from .crash_hosts import Host, HOSTS
from .crash_source import CrashSource, removal, styles


def collect(path, row):
    if row["type"] != "crashtest" or path.parent.name in {"animation", "balance"}:
        return []
    name = path.name if path.parent.name == "css-flexbox" else path.parent.name + "/" + path.name
    if row["urls"] != ["/css/css-flexbox/" + name] or row["references"]:
        raise ValueError("inconsistent Flex crash manifest")
    try:
        if name == "crashtests/fragmented-anon-box-remove.html":
            return [crash_fragmented.collect(path, name)]
        if name in crash_edit.EDIT:
            return [crash_edit.collect(path, name)]
        if name in crash_frames.FRAMES:
            return [crash_frames.collect(path, name)]
        if name == "fixedpos-video-in-abspos-quirk-crash.html":
            return [crash_media.collect(path, name)]
        if name in ("negative-available-size-crash.html", "zero-content-size-with-scrollbar-crash.html"):
            source = GutterSource(path)
        elif name in CONTROLS:
            source = Controls(path)
        elif name in HOSTS:
            source = Host(path)
        else:
            source = CrashSource(path)
            styles(source)
            if source.scripts:
                removal(source)
        operations = [request(node) for node in source.roots]
        return [dict(kind="crash", name=name, comparison="nodes-text-layouts-removals",
                     requests=[op for op, _ in operations], expected=[events for _, events in operations])]
    except (AttributeError, KeyError, OSError, ValueError, TypeError) as exc:
        return [dict(kind="unsupported", name=name, reason="crash program: " + str(exc))]


def compare(case, responses):
    if case.get("comparison") == "native-fragmented-image-events":
        return crash_fragmented.compare(case, responses)
    ok = responses and responses == case["expected"] and len(responses) == len(case["requests"])
    return dict(status="passed" if ok else "failed", actual=responses)
