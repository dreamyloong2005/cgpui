"""Native Flex value requests. No expected value crosses the native boundary."""


def unsupported(line, reason):
    return dict(kind="unsupported", name=f"L{line}", line=line, reason=reason)


def _hex(value):
    if not isinstance(value, str):
        raise ValueError("expected a CSS string")
    return value.encode("utf-8").hex() or "-"


def query(line, operation, property_, inputs, expected, context=None, label=""):
    context = context or {}
    fields = [operation, _hex(property_), str(context.get("em", 16)),
              str(context.get("container_width", 0)), *map(_hex, inputs)]
    if isinstance(expected, list):
        # Numeric alternatives in the pinned CSSOM tests permit scientific
        # notation. Our native serializer uses fixed notation.
        fixed = [x for x in expected if x.isdigit()]
        if len(fixed) != 1 or any(float(x) != float(fixed[0]) for x in expected):
            raise ValueError("unrecognized WPT alternatives")
        expected = fixed[0]
    if expected is not None and (not isinstance(expected, str) or "\n" in expected):
        raise ValueError("expected a single CSS value")
    return dict(kind="css", request=" ".join(fields),
                expected="invalid" if expected is None else "ok:" + expected,
                name=f"L{line} {operation} {property_} {label}".strip(), line=line)


def declaration(style):
    return ";".join(k + ":" + v for k, v in style.items())
