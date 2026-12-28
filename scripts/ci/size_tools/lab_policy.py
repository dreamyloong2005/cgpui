"""Component Lab release identities. No compiler, process or filesystem checks here."""
from . import studio_links
from .consumers import CONSUMERS

TRIPLE = 'x86_64-pc-windows-msvc'
MEMBERS = ('examples/component_lab', 'examples/hello_window', 'examples/workbench')
PACKAGES = {
    'lab_empty': 'component-lab', 'lab_button': 'component-lab', 'component_lab': 'component-lab',
    'hello_window': 'hello-window', 'example_workbench': 'example-workbench',
}
ENTRIES = {
    'lab_empty': 'component_lab/empty.cpp', 'lab_button': 'component_lab/button.cpp',
    'component_lab': 'component_lab/main.cpp', 'hello_window': 'hello_window/main.cpp',
    'example_workbench': 'workbench/main.cpp',
}
SCENES = {
    'lab_empty': 'empty-window', 'lab_button': 'button', 'component_lab': 'progress',
    'hello_window': 'hello-text-input', 'example_workbench': 'workbench-widgets',
}


def expected_owners(name):
    common = studio_links.COMMON
    if name == 'hello_window':
        common = common - {'cgpui_app'}
    return common | {'cgpui_' + PACKAGES[name]}


def check_imports(rows):
    studio_links.check_imports(rows, names=CONSUMERS)


def policy():
    # These are versioned build targets, not runtime backend selections or a
    # claim that a particular function from every input survived the linker.
    return dict(features=dict(SCENES), linked_backends=['dx12', 'vulkan'],
                signing='no-embedded-pe-certificate', crt='MT', version='lab-msvc-1')
