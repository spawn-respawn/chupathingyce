# Tags / object schema migration plan

`games/halo/tags` is 17,214 C lines across 18 files. The migration is staged so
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
4. **Tag runtime/files** — port remaining `tag_groups.c`, `files.c`, and
   `files_windows.c` policy; keep OS file/cache/address translation C bridges.

Still C after this commit: all schema tables, validator engine, and file/cache
adapters (~16.8k lines).
