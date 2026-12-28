"""Route flow panels without importing the control builders in request encoders."""
from importlib import import_module

_MODES = ("figure", "document_item", "label_flow", "replaced", "classic", "baselines",
          "basis", "generated", "scroll_fixed", "floats", "forms", "overflow", "scroll_matrix",
          "scroll_text", "line_runs", "sizing")


def mode(surface):
    kinds = [name for name in _MODES if name in surface]
    if len(kinds) > 1:
        raise ValueError("ambiguous panel flow")
    return kinds[0] if kinds else None


def _adapter(name, suffix):
    if name not in _MODES:
        raise ValueError("unknown panel flow")
    return import_module(f".{name}_ink{suffix}", __package__)


def requests(name, case, request):
    return _adapter(name, "_source").requests(case, request)


def compare(name, case, results, compare_boxes):
    return _adapter(name, "").compare(case, results, compare_boxes)
