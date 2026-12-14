"""Build converted-host binding metadata from the port's real action order, settings and labels."""
import re
import sys
from pathlib import Path


def generate(xinput, config, menus):
    table = xinput.split('binding_settings[NUMBER_OF_HALO_KEYBOARD_ACTIONS] =', 1)[1].split('};', 1)[0]
    actions = re.findall(r'"controls\.(\w+)"', table)
    defaults = dict(re.findall(r'\{ "controls\.(\w+)", _config_string, "\\"([^"\\]*)\\""', config))
    labels = dict(re.findall(r'\{ "controls\.(\w+)", L"([^"]+)"', menus))
    if not actions or set(actions) != set(labels) or len(actions) != len(labels):
        raise ValueError('keyboard action order and Controls Setup disagree')
    lines = [f'{{"{name}", "{labels[name]}", "{defaults[name]}"}},' for name in actions]
    return ('#include "halo_controls.h"\n#include <assert.h>\n'
            'const struct halo_control_definition actions[] = {\n' + '\n'.join(lines) +
            '\n};\nstatic_assert(SDL_arraysize(actions) == NUMBER_OF_HALO_KEYBOARD_ACTIONS, "missing Halo action");\n')


if __name__ == '__main__':
    Path(sys.argv[4]).write_text(generate(*(Path(p).read_text() for p in sys.argv[1:4])))
