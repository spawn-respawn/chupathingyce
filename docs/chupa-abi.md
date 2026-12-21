# Removing the Xbox ABI from the converted shell

The standalone engine and live entity snapshots do not require Xbox pointers.
The converted shell still does. A pointer-free catalog is a new way to read a
resource, not evidence that the old reader has stopped running.

## Measure callers

On a single-architecture macOS build, run from the repository root:

```sh
ninja chupa
python3 tools/chupa_abi_audit.py
python3 tools/chupa_abi_audit.py --list tag_get
```

The audit counts direct object inputs with an undefined reference to each
symbol, not calls per frame. Counts overlap. Same-file calls, inlined address
conversions, archives, and raw structure layout dependencies can be invisible.
For example, the shell uses the bitmap and sample catalogs for byte-range
checks even when no separate object imports their public metadata functions.
A zero count is not a removal criterion.

## Migration rule and cost checks

A migrated reader must replace its legacy implementation in `build/chupa`,
not wrap it. The map-backed target can retain a separate provider. For example,
`equipment_read` and `machine_read` are defined by the converted catalog itself;
the two providers share `games/halo/gameplay/objects/definition_values.h`.
The catalog allocates one level block for dense records, class details and a
one-based slot index (one byte through 255 objects, two bytes thereafter).
Gameplay checks full datums. The public resource API uses level-local slots.

Compare the same configuration, compiler and banks before and after changes:

```sh
size build/chupa
stat -f %z build/chupa
cc -O2 tools/tests/object_catalog_bench.c games/halo_chupa/object_catalog.c -o build/object-bench
build/object-bench build/chupa-content/bloodgulch/tags
nm build/macos/obj/chupa/object_catalog.o | grep -E ' T _(equipment|machine)_read$'
```

Record allocated bytes and the median of three runs. The benchmark times four
million randomized successful `chupa_object_info` calls including index selection
and checksum, not level opening or frame rendering. Compare checksums on the
same bank. The fixture tests also guard the slot-width boundary and a storage
budget for common objects. File size includes debug and link metadata; check
segment sizes separately.

## What still depends on the ABI

- **Definitions.** `games/halo/assets/cache/cache_files.c` resolves tag instances
  and base addresses. `games/halo/tags/tag_groups.h` embeds 32-bit addresses in
  blocks, references and data. Migrate each consumer, not just its input file.
  Equipment gameplay reads copied values through `equipment_read`. The shell
  validates full definition and audio identifiers, including for network pickup
  messages. The map-backed build retains the original reader. The load-time
  render-bounds fix in `models.c` still mutates legacy definitions, and shared
  item data, animation and physics still depend on legacy structures.
- **Runtime storage.** The converted `source/memory/data.c` uses native
  fixed slots for allocation, lookup, deletion, reset and ordered traversal.
  Its view borrows the original rows and mirrors allocator counters back to
  the checkpoint header. No pointer registry or shadow pool survives a revert.
  External arrays (notably script syntax), the 0x38-byte header, the backing
  allocation and pointers inside records still require the Xbox adapter.
- **State and resources.** `games/halo/campaign/saved games/game_state.c` saves
  memory images. A storage change needs a versioned save format or an explicit
  compatibility reader. The fallback renderer and texture cache also keep
  translated addresses; a successful live Metal frame does not remove them.
- **Build and allocation.** `source/cseries/xbox_address.h` defines a 4 GiB
  virtual address window, reserved in `port/linux/src/xbox_memory.c`. The
  shared LP64 build still rewrites legacy sources in `tools/lp64_build.py`.
  Do not remove the reservation while callers still use translated addresses.

## Generated LP64 source boundary

The LP64 desktop and server build graph compiles the 41 reusable engine C
units directly with the target's native ABI. None of `engine/` enters the
rewrite or MSVC semantics scan. The objects retain their link order and
paths. The voice jitter buffer uses 32-bit milliseconds and counters so
both sides of that boundary agree, including across clock wrap.

The legacy mirror is now `build/<target>/legacy-lp64/`. A distinct path
keeps stale generated engine headers in the old `lp64/` directory from
shadowing source headers. The base input inventory dropped from 2,218 to
2,103 files. Of those, 1,162 actually change under the token/format rewrite
(708 under `games/`, 264 under `port/`, 173 under `source/`, 17 under
`server/`). These are source inventory counts, not a count of linked units
or a percentage of ABI removal. Optional platform roots add more files.

The stock and Chupa datum providers now both compile `source/memory/data.c`
and include `source/memory/data.h` directly. Handles are signed 32-bit values
(including `NONE`); signatures are unsigned 32-bit values. Unlike the engine,
these files still require Halo flags, translated row addresses, and rewritten
dependencies such as `cseries.h`. List such modules in `DIRECT_GAME_FILES`.
Configuration removes obsolete generated copies with the rewrite's matching
`#line` marker. Verify both include spellings with `ninja -t deps`; the
original header must appear, not a generated copy or an untracked system
include.

Run `python3 -m pytest -q tools/test_lp64_build.py tools/test_voice.py` to
check the build boundary and jitter timing. For the next group, audit
`long` fields, call signatures and matching format specifiers together.
Use `python3 tools/lp64_rewrite.py --check FILE...` as a first check; even
an unchanged implementation can still depend on rewritten headers. Verify
the actual include graph before taking it out of the mirror.

Run `CHUPA_TEST_BANKS=build/chupa-content python3 -m unittest tools.test_chupa_datum`
after building the macOS shell. It relinks a control with the original datum
object, records a seeded 300-tick match and compares the replay hashes with
the native provider. This tests gameplay determinism, not save compatibility.

The next useful gate is a converted-only playthrough with targeted legacy
lookups disabled for one migrated category. Test pickup, expiration, respawn,
level reload and fallback, not just a stationary match. Full removal requires a
build without translation or layout rewriting that also passes save/load and
level-transition tests. Parsing old v5 data offline can remain a separate task.
