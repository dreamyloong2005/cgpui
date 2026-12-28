"""Small computed length grammar for static WPT host boxes."""
import re

_TERM = r"-?(?:\d+(?:\.\d+)?|\.\d+)(?:px|%)"
_CALC = re.compile(rf"calc\(({_TERM})\s+([+-])\s+({_TERM})\)")


def px(value):
    if not re.fullmatch(r"-?\d+(?:\.\d+)?px", value):
        raise ValueError("unsupported box length: " + value)
    return float(value[:-2])


def linear_size(value):
    # Forward item declarations intact, including a cyclic 0% term.
    return bool(_CALC.fullmatch(value))


def external_limit(value, basis):
    """Only a definite, external block supplies this percentage basis."""
    def resolve(term):
        if term.endswith("%"):
            return float(term[:-1]) * basis / 100
        return float(term[:-2])

    if match := _CALC.fullmatch(value):
        left, sign, right = match.groups()
        return max(0, resolve(left) + (1 if sign == "+" else -1) * resolve(right))
    if value.endswith("%") and re.fullmatch(_TERM, value):
        return max(0, resolve(value))
    raise ValueError("unknown external grid limit: " + value)
