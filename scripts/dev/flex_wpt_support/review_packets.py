"""Capture the three human-only suites in the same run as the automated checks."""
from copy import deepcopy
from hashlib import sha256
import json

from . import manual_gallery, manual_page_gallery, manual_pages, manual_review
from . import provenance, review_binding, review_form, visual_gallery, visual_review
from .reference_labels import defaults


def validate(directory, folder, report):
    path = directory.resolve()
    if path.exists() or path.is_relative_to(folder.parents[1].resolve()):
        raise ValueError("use a new review directory outside the pinned WPT checkout")
    if report and report.resolve().is_relative_to(path):
        raise ValueError("keep the full report separate from the review evidence")


def _link(target, html, pending, cases):
    page = target.with_suffix(".html")
    with page.open("x", encoding="utf-8", newline="\n") as out:
        out.write("\n".join(html))
    digest = sha256(target.read_bytes()).hexdigest()
    gallery_hash = sha256(page.read_bytes()).hexdigest()
    for index, case in enumerate(cases, 1):
        base = pending.pop(case["file"])
        if base["review"] != case["review"] or base["status"] != "unsupported":
            raise ValueError("missing or mismatched native observation")
        if base["kind"] == "visual" and base["actual"] != case["actual"]:
            raise ValueError("visual snapshot does not reproduce the full run")
        base.update(evidence=dict(sha256=digest, gallery_sha256=gallery_hash, source_sha256=case["source_sha256"],
                                  href=f"{page.name}#case-{index}"))


def record(directory, folder, rows, checks, browser, stamp, tools):
    pending = {c["file"]: c for c in checks if rows[c["file"]]["type"] in ("visual", "manual")}
    if len(pending) != 37 or any(c["status"] != "unsupported" for c in pending.values()):
        raise ValueError("require the complete pending set, including visual measurements")
    visual = [deepcopy(c) for c in pending.values() if c["kind"] == "visual"]
    face, em = defaults(browser)
    manual = manual_review.inputs(folder, rows, face, em)
    pages = manual_pages.inputs(folder, rows, face, em)
    panels = list(visual_review.capture(visual))
    frames = manual_review.capture(manual)
    manual_pages.capture(pages)
    if not stamp.get("inputs_sha256") or stamp != provenance.workspace():
        raise ValueError("changed inputs: repeat the entire run before producing evidence")
    directory.mkdir(parents=True, exist_ok=False)
    v, m, p = (directory / name for name in ("visual.json", "manual.json", "pages.json"))
    visual_review.write(v, folder, stamp, tools, visual, panels)
    manual_review.write(m, stamp, tools, face, em, manual, frames)
    manual_pages.write(p, stamp, tools, pages)
    _link(v, visual_gallery.gallery(v), pending, visual)
    _link(m, manual_gallery.gallery(m.read_bytes()), pending, manual)
    _link(p, manual_page_gallery.gallery(p.read_bytes()), pending, pages)
    if pending:
        raise ValueError("missing review images")
    sheet = review_binding.sheet(checks, stamp)
    with (directory / "pending.json").open("x", encoding="utf-8") as out:
        json.dump(sheet, out, indent=2, ensure_ascii=False)
    with (directory / "index.html").open("x", encoding="utf-8") as out:
        out.write(review_form.html(sheet))
