"""Independent assertions for native borders, Ahem coverage and composite."""
from . import protocol, visual_pixels, writing_ink_control


def _image(view, boxes, words):
    a, first = boxes.split(maxsplit=1)
    b, last = words.split(maxsplit=1)
    joined = f"{int(a)+int(b)} {first} {last}"
    return [visual_pixels.render(view, stream)[1] for stream in (boxes, words, joined)]


def panel(host, control, fixed, native):
    view = fixed[0]
    actual = _image(view, *native)
    goal = _image(view, *writing_ink_control.layers(control, fixed))
    count = sum(len(item["letters"]) for item in host["items"])
    if (not count or len(actual[0]["rectangles"]) != 1+2*len(host["items"]) or
            len(actual[1]["rectangles"]) != count or
            any(layer["glyph_runs"] for layer in actual) or
            any(r["border"] or r["rgb"] != "000000" for r in actual[1]["rectangles"])):
        raise ValueError("invalid native writing panel")
    hashes = [dict(actual_sha256=a["sha256"], control_sha256=b["sha256"], match=a["sha256"] == b["sha256"])
              for a, b in zip(actual, goal, strict=True)]
    return dict(actual_sha256=hashes[2]["actual_sha256"], control_sha256=hashes[2]["control_sha256"],
                match=all(h["match"] for h in hashes), boxes=hashes[0], ahem=hashes[1],
                glyph_count=count, viewport=view)


def compare(case, results, compare_boxes):
    frames, layers = [], []
    for box, (_, raw) in zip(case["boxes"], results, strict=True):
        geometry, boxes, words = raw.split("|")
        frames.append(protocol.rectangles(box, geometry))
        layers.append((boxes, words))
    result = compare_boxes(case, frames)
    details = [panel(*args) for args in zip(case["surface"]["writing"], case["writing_controls"],
                                            case["expected"], layers, strict=True)]
    if not details or not all(row["match"] for row in details):
        result.update(status="failed", reason="writing-mode panel pixel mismatch")
    return dict(result, writing_ink=details)
