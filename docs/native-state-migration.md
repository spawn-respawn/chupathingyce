# Native state and resource migration: feasibility at `a8872337d`

**Use the allocation sites to declare ownership and the tag schemas to locate validated inputs. Neither describes enough to serialize a world.** Start with one vertical slice: import scenario device groups, instantiate mutable groups, and round-trip them. Use object headers plus their backing blocks as the second test before extracting an engine registry. This is a design investigation, not a runtime change.

## Mutable state: keep the legacy image contract separate

[game_state.c](../games/halo/campaign/saved%20games/game_state.c) has two distinct mechanisms:

- `game_state_malloc` advances a contiguous CPU cursor and hashes each allocation size. `game_state_allocation_record` is diagnostic. Plain globals don't enter the 256-entry `game_state_allocations` table. Changing the sequence or sizes can invalidate the header checksum; changing only addresses can still break image validation.
- `game_state_allocation_new` records data arrays, pools and LRU caches. `game_state_image_data_valid` expects elements immediately after the live header; `game_state_image_memory_pool_valid` checks back-references into registered array storage; cache validation reinstalls callbacks. These are useful checks for importing an old image, not instructions for relocating it. Registration can return NULL at capacity; a required native region must instead fail initialization if it cannot register.

The closer precedent is [the shell clock](../games/halo_chupa/simulation_clock.c): arena-owned live state and a distinct compatibility slot. `game_state_image_accept` stages the clock before validating the image and commits it afterward. But `mcc_checkpoint_restore` can report failure **after** the image copy, and the console can read directly into live memory. Do not promise whole-world rollback on those paths without staging or rollback there too.

For the pilot, extend the Halo registration sites with an explicit opt-in logical ID, version, lifetime and codec. Keep legacy address/shape checks in Halo. Don't infer IDs from allocation order or names. Classify each plain allocation explicitly as persisted, derived or transient before removing its image storage. Keep a single authoritative mutable copy; refresh compatibility bytes only at capture. Follow the [engine dependency rule](../engine/README.md): no Halo structs or Xbox addressing in reusable code.

At a tick barrier, reject missing, duplicate or unsupported required regions and invalid spans; decode all regions into distinct candidate storage; validate references across candidates; then publish with no fallible work left. [DPM1](../engine/serialization/datum_checkpoint.c) commits one pool per successful restore. Calling it twice against live pools is not atomic. Initially restore into candidate pools with separate scratch; measure peak storage before splitting decode from commit. [Presentation snapshots](../engine/entities/snapshot.h) are not simulation ownership.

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
