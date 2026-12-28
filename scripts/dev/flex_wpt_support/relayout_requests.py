"""Replay each set of mutations on its own live tree, not on reference probes."""


def requests(case, request):
    final = case["boxes"]
    n = len(case["layers"]) if case.get("comparison") == "paired-native-boxes-and-ink" else len(final)
    stages = [case["before"], *case.get("during", []), final]
    if not 0 < n <= len(final) or any(len(s) != n for s in stages[:-1]):
        raise ValueError("inconsistent relayout roots")
    replay = ["relayout " + " ".join(request(s[i]).removeprefix("layout ") for s in stages)
              for i in range(n)]
    return replay + [request(b) for b in final[n:]]
