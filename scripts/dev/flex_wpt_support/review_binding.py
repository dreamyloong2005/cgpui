"""Attach explicit human decisions to independently replayed, byte-identical evidence."""
from . import corpus


def _pending(checks):
    for c in checks:
        if "evidence" not in c:
            continue
        if c["status"] != "unsupported" or c["review"]["human_verdict"] is not None:
            raise ValueError("only pending human observations can receive a decision")
        yield c


def sheet(checks, stamp):
    if not stamp.get("inputs_sha256"):
        raise ValueError("no input fingerprint")
    decisions = [dict(file=c["file"], **c["evidence"], verdict=None, note="") for c in _pending(checks)]
    if not decisions or len({d["file"] for d in decisions}) != len(decisions):
        raise ValueError("missing or duplicate reviews")
    return dict(revision=corpus.REV, workspace=stamp, reviewer="", decisions=decisions)


def apply(checks, stamp, signed):
    expected = sheet(checks, stamp)
    reviewer = signed.get("reviewer")
    if not isinstance(reviewer, str) or not reviewer.strip():
        raise ValueError("human reviewer name required")
    updates = []
    for case, entry, supplied in zip(_pending(checks), expected["decisions"], signed["decisions"], strict=True):
        verdict, note = supplied["verdict"], supplied["note"]
        if verdict not in (None, "passed", "failed") or not isinstance(note, str):
            raise ValueError("unknown verdict or note")
        if verdict is not None:
            if not note.strip():
                raise ValueError("provide an observation for each decision")
            updates.append((case, verdict, note.strip()))
        entry.update(verdict=verdict, note=note)
    if dict(expected, reviewer=reviewer) != signed:
        raise ValueError("review manifest, workspace or replay digest differs")
    # Validate the entire set before applying even one verdict.
    for case, verdict, note in updates:
        case["review"].update(human_verdict=verdict, reviewer=reviewer.strip(), observation=note)
        case.update(status=verdict, reason=note)
