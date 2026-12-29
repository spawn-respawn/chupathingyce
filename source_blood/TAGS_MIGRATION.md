# Tags / object schema migration plan

`source/tag_files` is 17,214 C lines across 18 files. The migration is staged so
the 12k schema tables have a portable Blood model instead of duplicating C
`offsetof`/`sizeof` macros.

## Staged batches

1. **Foundation (done here)**
   - `tag_schema.blood`: portable field/definition/group-list/layout records,
     flat indices, flags, offsets/sizes/maxima validation.
   - `tag_groups.blood`: tag field types, block/data bounds, empty-data policy,
     reference group checks, block index/maxima clamping.
2. **Schema tables (next, delegateable in four batches)**
   - groups/PC/OpenSauce (~1.2k)
   - objects/models (~2.4k)
   - collision/scenario (~3.1k)
   - render/effects (~6.0k)
   Generate explicit offset/size Blood records from the C schemas and verify
   against C reference values.
3. **Validator engine** — port `validation/tag_validate.c` (2,877 lines) on
   the Blood schema model; compare with `tools/tests/map_fuzz.c`.
4. **Tag runtime/files (ported)**
   - `tag_runtime.blood`: remaining `tag_groups.c` runtime policy (group/
     header/layout lookup, header/table validation, tag instance/tag/name/
     reference access, block element addressing, data pointer resolution,
     data file spans).
   - `tag_groups.blood`: `tag_groups.h` constants and the original
     `tag_groups.c` entry points over the runtime policy.
   - `files.blood`: `files.c`/`files.h` portable policy (file references,
     paths, volume names, stream policy, datastore entry table).
   - `files_windows.blood`: `files_windows.c` policy and stream entry points;
     OS handles/enumeration remain host adapters.
   - `tag_files.blood`: `tag_files.c`/`tag_files.h` tag-name stripping.

Schema-specific check callbacks and the tag validator dispatch are now ported
across the Blood schema modules (`tag_schema_collision/effects/models/objects/
render/scenario.blood` and `validation/tag_validate.blood`). Still host
boundaries: OS file handles, cache file loaders, address translation and
map-runtime bootstrap.

`tools/c_to_blood_draft.py` generates reviewable Blood drafts from C files
for mechanical sections. Drafts never overwrite verified modules and mark
unsupported pointer/control-flow with TODO; they are not proofs of parity.
Tests: `python3 -m pytest -q tools/test_c_to_blood_draft.py`.
