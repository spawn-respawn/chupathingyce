"""Bundle the standalone Metal translation unit for runtime compilation."""
import json
import sys
from pathlib import Path

scene, world, output = map(Path, sys.argv[1:])
source = scene.read_text().replace('#include "world.metal"', world.read_text())
lines = (json.dumps(line) for line in source.splitlines(keepends=True))
output.write_text('static NSString *const shaders = @' + '\n'.join(lines) + ';\n')
