"""Verify fixed and user-supplied shader separation in a single consumer."""
from check_scene_shader_payloads import check


def check_consumer(path, platform, counts, fixed, external):
    data = path.read_bytes()
    passed = True
    for name, shaders in fixed.items():
        passed &= check(path, platform, bool(counts[name]), shaders, name, data=data)
    # Only S2 consumers can share S4's fullscreen VS; its exact count was checked above.
    aliases = {'dx_vs': 'filter_vertex_dxil', 'vk_vs': 'filter_vertex_shader_spirv'}
    absent = set()
    for kind, name, shaders in external:
        shared, unique = [], {}
        for key, stage in shaders.items():
            if (kind == 'S4' and counts['image-filter'] and key in aliases
                    and stage == fixed['image-filter'][aliases[key]]):
                shared.append(key)
            elif stage not in absent:
                # Shared S5 vertex stages: deduplicate by bytes, never by file or slot.
                unique[key] = stage
                absent.add(stage)
        label = f'{kind} {name}' + (f' S2-shared={shared}' if shared else '')
        passed &= check(path, platform, False, unique, label, data=data)
    return passed
