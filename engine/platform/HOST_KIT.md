# Host implementation kit

A host that links the Blood `chupa.engine` archive directly (no engine C
adapter units) still has to satisfy the 33 `chupa_host_*` symbols in
[HOST_SERVICES.md](HOST_SERVICES.md). Most are trivial callback thunks; the
kit supplies them so a new game only implements window/input/renderer/audio and
its own game callbacks.

| Source | Symbols | Notes |
| --- | ---: | --- |
| `engine/platform/host_kit.c` | 24 | callback thunks (`chupa_host_ai_*`, `_assets_*`, `_core_sort_after`, `_entities_codec_*`, `_memory_hash_inspect`, `_surface_*`, `_physics_bsp2d_read`, `_state_*`) |
| `engine/platform/host_glb.c` | 4 | stb PNG/JPEG decode into caller buffers + optional KTX2 callback bridge |
| `engine/platform/world_catalog.c` | 5 | file-backed catalog/world visit; compile with `-DCHUPA_BLOOD_WORLD_CATALOG` |
| `engine/assets/asset_source.c` | (helpers) | memory/file `chupa_asset_source` used by catalog; compile **without** route macros |

Link the Blood package archive (`libchupa_blood.a`) with those four sources
and the backend bridges from [BACKENDS.md](BACKENDS.md). Do not combine the kit
with the C adapter build that defines the same symbols through
`CHUPA_BLOOD_*` route macros.

Example C probe (also exercised by `tools/test_engine_package.py`):

```sh
cc -std=c11 -Iengine host.c \
  engine/platform/host_kit.c engine/platform/host_glb.c \
  engine/platform/world_catalog.c engine/assets/asset_source.c \
  -DCHUPA_BLOOD_WORLD_CATALOG=1 build/engine/libchupa_blood.a -lm
```
