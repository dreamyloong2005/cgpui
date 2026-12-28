"""Bind an R0 interleaved campaign to two supplied builds. No process or desktop access."""
if __package__:
    from . import benchmark_evidence as files, measure_static_theme as driver
    from . import static_theme_version_samples as versions
else:
    import benchmark_evidence as files
    import measure_static_theme as driver
    import static_theme_version_samples as versions


def inputs_for(builds, backend, observed, pairs, desktop, environment, *, reserve=False):
    order = [f'{role}-{mode}' for role, mode in versions.launches(pairs)]
    if backend not in ('dx12', 'vulkan') or type(observed) is not bool:
        raise ValueError('Expected Windows Vulkan or DX12 and one observer setting')
    driver.host.admit(desktop)
    driver.host.validate_environment(environment)
    if type(reserve) is not bool or (reserve and builds['baseline'] != builds['candidate']):
        raise ValueError('Paint reservation requires the same program and database')
    selected = {role: dict(binary=files.identity(exe), database=files.identity(db),
                           selected=driver.release_commands(db, reserve=reserve)) for role, (exe, db) in builds.items()}
    binaries = [b['binary'] for b in selected.values()]
    if reserve:
        files.same(selected['baseline'], selected['candidate'], 'reserve build')
    if any(not b['size'] for b in binaries) or (not reserve and len({b['sha256'] for b in binaries}) != 2):
        raise ValueError('Expected two nonempty distinct binaries')
    return dict(backend=backend, path='observed' if observed else 'plain', builds=selected,
                order=order, host=desktop, environment=environment, **({'reserve_bytes': 2097152} if reserve else {}))


def check_builds(builds, inputs):
    for role, (exe, db) in builds.items():
        for key, path in (('binary', exe), ('database', db)):
            files.same(inputs['builds'][role][key], files.identity(path), f'{role} {key}')


def verify(builds, output, backend, observed, pairs, *, reserve=False):
    recorded = files.read(output / 'inputs.json')
    inputs = inputs_for(builds, backend, observed, pairs, recorded['host'], recorded['environment'], reserve=reserve)
    files.same(inputs, recorded, 'version inputs')
    evidence, runs = [], []
    for i, (role, mode) in enumerate(versions.launches(pairs)):
        receipt, data = files.completed_log(output, i, inputs['order'][i], inputs['host'])
        budget = inputs['reserve_bytes'] if reserve and role == 'candidate' else 0
        run = driver.samples.parse(data.decode('utf-8', errors='surrogateescape'), mode, reserve_bytes=budget)
        if run['backend'] != backend or run['observed'] != int(observed):
            raise ValueError('Unexpected backend or observer setting')
        evidence.append(receipt)
        runs.append(run)
    summary = versions.summarize(runs)
    files.same(dict(inputs=inputs, evidence=evidence, summary=summary),
               files.read(output / 'report.json'), 'version report')
    check_builds(builds, inputs)
    return summary
