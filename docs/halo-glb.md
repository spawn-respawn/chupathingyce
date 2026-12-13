# Side-by-side Halo 1 model export

Use trusted local game files. Both tools require a new output directory **outside** the input tree. Neither installs assets into Halo or changes the original loader. Keep generated content local.

## Compiled Xbox v5 maps

Install the dependencies below, then run:

```sh
.venv/bin/python tools/halo_maps.py \
  "$HOME/Library/Application Support/ChupathingyCE/maps" build/halo-assets/new --editable
.venv/bin/python tools/halo_preview.py build/halo-assets/new
.venv/bin/python tools/halo_preview.py build/halo-assets/new --opaque
```

Each map is copied to `source/` and verified with SHA-256 before parsing the copy. `manifest.json` lists checksums and counts. Each `*.map.json` lists every tag in index order with its original path and four-character class. `file` links to a SHA-256-addressed GLB, PNG or JSON object. `fallbacks` identifies placeholder materials, `error` describes an attempted export that failed, and entries without any of these fields are inventory only. Same names in different maps do not imply identical content.

`--editable` also makes ordinary independent copies under `editable/{glb,png,json,animations,shaders}/` with sanitized names. Differing versions get a hash suffix after the first. Use the per-map index for exact provenance. Choose a persistent location outside `build/` for long-term edits; build cleanups may remove ignored files.

### Visual library

- `bitm`: level-zero PNGs for each 2D frame, volume slice and cube face (Xbox storage order). The map index `images[].files` is authoritative; `file` is just the first PNG. Packed color, luminance/alpha, P8 bump and DXT1/3/5 are supported. This is not a lossless archive of mip chains or sprite placement metadata.
- `soso`, `senv`, `schi`, `sotr`, `sgla`, `smet`, `spla`, `swat`: JSON with named parameters, flags, stages and links relative to the library root. Model materials carry these records under `extras.halo`. The base GLBs use opaque previews, not a port of the Xbox shader pipeline. Keep `objects/` with the library for access to secondary maps.
- `antr`: 30 Hz animation-only GLBs with named nodes and local transforms. Root motion deltas (meters and yaw), clip type and loop frame are extras. Overlay and replacement clips need their original composition rules for game playback. Missing source node names get placeholders, not guessed bindings.
- `previews/`: Blender-oriented GLBs with detail bakes, specular and emission masks, transparency and selected bump maps. View-dependent reflections, dynamic color changes, scrolling, multi-stage combiners and framebuffer effects are not faithfully rendered. Use `animated/` (`--opaque`) for the standalone engine, which rejects nonopaque materials. Animation is attached only when the map path, ordered joint names and hierarchy match. Each output has its own `index.json` and must not exist before running the command. Both commands read `objects/`, not edited copies.

The tool also exports ordered Unicode and legacy string lists. It does not convert sound, BSPs, gameplay or UI definitions. A successful run does not imply complete coverage. Inspect `error` and `fallbacks` in the per-map files. The loose HEK tool below has narrower scope.

## Loose HEK tags

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r tools/requirements-halo-glb.txt
.venv/bin/python tools/halo_glb.py /path/to/tags build/modern-v1
.venv/bin/python -m unittest tools.test_halo_glb
```

The output directory must not exist. Pick a new version name to rebuild. For example, `props/crate.model` becomes `props/crate.model.glb`; retaining the source suffix prevents collisions with `.gbxmodel`. Open the GLB independently in Blender. `manifest.json` maps each source path to either `glb` (relative to the output root) or `error`. Missing dependencies and unsupported shaders fail that model, not the whole batch. A partial or empty export exits nonzero. No runtime lookup or automatic substitution is installed.

## Scope

- First permutation per region, highest available geometry, indexed triangles, normals, UV0, named joints, bind pose and skin weights. Converts world units to meters and Z-up to Y-up. No animation clips, markers, collision, alternate permutations or lower LODs. The current engine viewer has a separate 60-joint limit.
- Opaque `.shader_model` diffuse maps only. Single linear 2D `.bitmap` images in DXT1/3/5 or A8R8G8B8/X8R8G8B8 become embedded RGB PNGs. Alpha, detail, multipurpose masks, color changes and reflections are not reconstructed. This is format conversion, not remastering.
- Test fixtures are generated, not shipped game content. Before bulk adoption compare real exports against the original for orientation, UVs, joint rotations and region choices. Keep tags as the source of truth until those checks and missing features are covered.
