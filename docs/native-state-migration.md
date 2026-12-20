# Native state and resource migration: feasibility at `a8872337d`

**Use the allocation sites to declare ownership and the tag schemas to locate validated inputs. Neither describes enough to serialize a world.** Start with one vertical slice: import scenario device groups, instantiate mutable groups, and round-trip them. Use object headers plus their backing blocks as the second test before extracting an engine registry. The feasibility notes below describe the baseline. The five-step pilot is now implemented as follows.

## Implementation status

- [Device definitions](../games/halo/gameplay/devices/device_group_definition.h) share the loaded scenario row with the validation schema. Map setup projects it once, then instantiates by slot. Only the converted macOS shell switches mutable groups to [native storage](../games/halo/gameplay/devices/device_group_store.h); the stock game retains legacy rows.
- The shell keeps the original 8,248-byte allocation. Saves write allocator counters and occupied rows, clearing holes without changing the guest data address. Restore verifies registration, stages the clock, groups and light volumes through [the registry](../engine/state/registry.h), and publishes after legacy checks and MCC restore. This does not make the legacy image copy itself transactional.
- [Light volumes](../games/halo/gameplay/objects/widgets/light_volumes.c) and [lightning](../games/halo/gameplay/objects/widgets/lightning.c) use separate map-reset native arrays in the converted shell. Widgets still hold full handles. Only the generation and definition index survive capture; the other two bytes of each eight-byte row are unused. The original array supplies the map seed and remains an image slot, not a live mirror.
- [Simulation pools](../games/halo_chupa/simulation_pools.h) exposes a **partial, same-map** CST1 checkpoint of the actual device-group, light-volume and lightning pools at a tick barrier. The caller must keep tags and referring widgets/objects consistent. Do not use this to rewind a world independently. Both file import and CST1 reuse the same candidates and field codecs. File saves retain the fixed legacy image layout; they are not CST1 files.
- [The object pilot](../games/halo_chupa/object_store.h) is standalone. Full handles own blocks, growth can move to the tail, and compaction reclaims holes. Metadata is charged separately, so legacy garbage-collection thresholds are not portable unchanged. Live Halo objects still use the original pool.
- [The native checkpoint pilot](../games/halo_chupa/world_checkpoint.c) uses CST1 framing, DPM1 allocator state and [explicit scalar schemas](../engine/serialization/schema.h). Block payloads must already be pointer-free wire bytes. Restore packs blocks in slot order; physical fragmentation is not checkpoint state. The pilot cannot load a legacy save directly and does not serialize arbitrary object graphs or tags.

Run `CHUPA_SANITIZE=1 python3 -m pytest -q tools/test_native_state.py` for standalone coverage, including an invalid final block owner with a recomputed CRC. The optional converted-bank replay probe in [clock_replay.c](../tools/tests/clock_replay.c) separately exercises the actual file path. It is not part of the standalone tests.

### Measurements and parity

- `CC='cc -O2' python3 -m pytest -qs tools/test_native_state.py` reports CPU time without enforcing a timing threshold. On arm64 macOS, 100 full two-pool save/restore pairs averaged 328–375 µs per pair across two runs. This includes checksums and publication, not file I/O or a whole simulation tick.
- 1,024 groups + 2,048 volumes: 24,576 live row bytes, 24,576 reusable candidate bytes, 26,704 maximum CST1 bytes. The volume migration adds 16,384 live + 16,384 staging bytes, excluding descriptors. The legacy 16,440-byte volume slot remains reserved. No per-widget heap allocations. Direct candidate decode also removes the object pilot's separate scratch requirement (8,192 bytes in its fixture).
- Adding 256 lightning rows brings the totals to 26,624 bytes each for live and candidate rows and 28,788 maximum wire bytes. The same benchmark measured 405 µs per full three-pool pair. The 2,104-byte lightning image slot is unchanged.
- After `ninja build/chupa`, run `CHUPA_TEST_BANKS="$PWD/build/chupa-content" python3 -m pytest -q tools/test_chupa_datum.py` with converted UI and Blood Gulch banks. The tick-120 probe creates a hole through the widget API, restores the file, moves native volume storage, checks logical restoration and the next allocation, then resumes the original simulation for the 300-tick comparison.

### Xbox window removal ledger

| Dependency | Remaining work |
| --- | --- |
| Device groups, light volumes and lightning | Gameplay no longer resolves guest rows. Remove slot registration and name-derived seed dependency only when the legacy image contract is retired or isolated. |
| [Objects](../games/halo/gameplay/objects/objects.c) and [widgets](../games/halo/gameplay/objects/widgets/widgets.c) | Direct header walks still translate `object_header_data->data`; move headers with movable owners. Widget chains still live in a legacy array. |
| [Actors](../games/halo/campaign/ai/actors.c), [script threads/globals](../games/halo/campaign/hs/hs_runtime.c), [effects/locations](../games/halo/effects/effects.c) | Still allocated by `game_state_data_new`. Audit embedded addresses and cross-pool handles before migrating each owner. |
| [Array access](../source/memory/data.c), image validation, tag blocks and platform allocations | Guest translation also occurs in generated LP64 code. Check both generated and handwritten consumers before removing [the reservation](../port/linux/src/xbox_memory.c); require a no-window startup, map load and replay first. |

## Mutable state: keep the legacy image contract separate

[game_state.c](../games/halo/campaign/saved%20games/game_state.c) has two distinct mechanisms:

- `game_state_malloc` advances a contiguous CPU cursor and hashes each allocation size. `game_state_allocation_record` is diagnostic. Plain globals don't enter the 256-entry `game_state_allocations` table. Changing the sequence or sizes can invalidate the header checksum; changing only addresses can still break image validation.
- `game_state_allocation_new` records data arrays, pools and LRU caches. `game_state_image_data_valid` expects elements immediately after the live header; `game_state_image_memory_pool_valid` checks back-references into registered array storage; cache validation reinstalls callbacks. These are useful checks for importing an old image, not instructions for relocating it. Registration can return NULL at capacity; a required native region must instead fail initialization if it cannot register.

The closer precedent is [the shell clock](../games/halo_chupa/simulation_clock.c): arena-owned live state and a distinct compatibility slot. `game_state_image_accept` stages the clock before validating the image and commits it afterward. But `mcc_checkpoint_restore` can report failure **after** the image copy, and the console can read directly into live memory. Do not promise whole-world rollback on those paths without staging or rollback there too.

For the pilot, extend the Halo registration sites with an explicit opt-in logical ID, version, lifetime and codec. Keep legacy address/shape checks in Halo. Don't infer IDs from allocation order or names. Classify each plain allocation explicitly as persisted, derived or transient before removing its image storage. Keep a single authoritative mutable copy; refresh compatibility bytes only at capture. Follow the [engine dependency rule](../engine/README.md): no Halo structs or Xbox addressing in reusable code.

At a tick barrier, reject missing, duplicate or unsupported required regions and invalid spans; decode all regions into distinct candidate storage; validate references across candidates; then publish with no fallible work left. [DPM1](../engine/serialization/datum_checkpoint.c) commits one pool per successful restore. Calling it twice against live pools is not atomic. `chupa_datum_stage` now decodes directly into isolated candidate rows; a failed stage can leave those rows partially populated. [Presentation snapshots](../engine/entities/snapshot.h) are not simulation ownership.

## Pilot 1: device groups exercise both seams

**Import.** [The scenario schema](../games/halo/tags/schema/tag_schema_scenario.c) describes the group block, its name and placement indices. `device_group_fields` lists only the name. [The schema contract](../games/halo/tags/schema/tag_schema.h) omits ordinary scalars, uses compiler-derived offsets, permits corrections and supports deferred checks. Use the accepted layout after corrections and checks, not unvalidated file bytes. Project the `0x34`-byte source row into an ordered native list of initial value (`+0x20`) and change-once flag (bit 0 at `+0x24`), matching [create_initial_device_groups](../games/halo/gameplay/devices/devices.c). This is a gameplay projection, not a lossless tag export. Keep names separately if another consumer needs them. Test against the existing walk, then release the source in the fixture and read the projection again.

**Instantiate.** The [authored limit](../games/halo/maps/scenario/scenario.h) is 128; `devices_initialize` reserves 1,024 eight-byte runtime rows. Preserve scenario order, `NONE`, runtime-only deletion and map reset. `device_group_new` narrows a datum to a short slot. [Legacy lookup](../source/memory/data.c) allows generation-free indices under its array policy; [native lookup](../engine/entities/datum.h) requires a full handle. Resolve short slots explicitly in Halo, not by weakening engine lookup. A reused slot cannot detect a stale short reference. Audit [controls](../games/halo/gameplay/devices/device_controls.c) and [machines](../games/halo/gameplay/devices/device_machines.c) alongside `devices.c`; both access the array directly. Keep typed row access after resolution.

**Checkpoint sizing rules out a drop-in DPM1 slot.** With two flag bytes and four value bytes, the maximum DPM1 size is `24 + 1024 × (4 + 6) = 10,264` bytes. The [legacy header](../source/memory/data.h) plus rows is `56 + 1024 × 8 = 8,248` bytes per [data_allocation_size](../source/memory/data.c). The shortfall is **2,016 bytes**. For compatibility, retain the original allocation and translate allocator metadata and rows to/from that image. Test DPM1 separately as a native format. Don't resize the old slot or assume typical occupancy.

**Pass criteria:** compare initial values and flags, shared power/position indices, change-once behavior, runtime deletion/reuse, a full pool, and the next allocation after restore. Restore at another base. Reject a corrupt late row without changing live rows or allocator state. Compare old-image round trips separately from native round trips.

## Pilot 2: object headers and blocks must move together

[object_header_datum](../games/halo/gameplay/objects/objects.h) stores a pointer. [Object allocation, resize and free](../games/halo/gameplay/objects/objects.c) pass its address to the [movable pool](../source/memory/memory_pool.c). Compaction updates that owner field. A base-relative offset survives moving the arena, **not** moving a block within it. The legacy image validator also requires that owner field inside a registered image array. Moving only the headers breaks this relationship.

Prototype a stable full object handle mapped to a movable block. Resolve to a borrowed typed pointer only until the next operation that can move or free it. Save logical ownership and explicit payload fields, never pointer bytes. Exercise allocate, grow, shrink, free, compact and restore at a different base. Check payload preservation, owner uniqueness, stale handles, failed growth and contiguous-free accounting (object garbage collection uses it). Reject a bad owner in the second region after valid group decoding and verify neither region changed. Synthetic blocks prove ownership only, not portability of embedded object references.

## Extraction decision

Extract `engine/state/` when both pilots share staging and publication. Extract `engine/memory/block_pool` only after verifying movement and failure semantics. For resources, try a second projection with nested blocks and references before generalizing traversal into `engine/serialization/schema`. Keep source layout selection, corrections, field mappings and resource identity in Halo. For immutable spans, validate offset, length, alignment and owning region before resolution. Neither pilot removes the Xbox window or compiler rewriting by itself.

Existing baseline: [datum_test.c](../tools/tests/datum_test.c) covers generation reuse, late decode failure, corruption and allocator continuity for one pool. It does not exercise either Halo pilot or multi-region rollback.
