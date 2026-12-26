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
  shared LP64 build compiles fixed-width sources directly.
  Do not remove the reservation while callers still use translated addresses.

## Fixed-width game sources

The shared LP64 build compiles the checked-in game, platform, server and
engine files directly. There is no generated C mirror, rewrite command or
rewrite stamp. Old `build/<target>/lp64/` and `legacy-lp64/` directories
are unused. The MSVC semantics headers still supply forward declarations
and inline linkage; neither changes integer widths.

Use `int32_t` for signed game indices (including `NONE`) and `uint32_t`
for signatures, bit fields and wrapping clocks. Preserve the declared types
of host APIs, including native file offsets, pointer-sized values and
64-bit counters. New Xbox SDK declarations must also keep these widths;
`tools/xdk_headers.py` maps the original PDB types when generating the header.

This removes source rewriting, not Xbox address translation. Both datum
providers still handle guest addresses. The engine uses native C11; game
units retain their ABI flags and forced headers. Check the build graph with
`python3 -m pytest -q tools/test_lp64_build.py`.

Run `CHUPA_TEST_BANKS=build/chupa-content python3 -m unittest tools.test_chupa_datum`
after building the macOS shell. It relinks a control with the original datum
object, records a seeded 300-tick match and compares the replay hashes with
the native provider. This tests gameplay determinism, not save compatibility.

The next useful gate is a converted-only playthrough with targeted legacy
lookups disabled for one migrated category. Test pickup, expiration, respawn,
level reload and fallback, not just a stationary match. Full removal requires a
build without address translation that also passes save/load and
level-transition tests. Parsing old v5 data offline can remain a separate task.
