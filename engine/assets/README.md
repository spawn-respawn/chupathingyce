# Asset loading

`asset_source.h` provides an exact, bounds-checked read interface over a
file, memory, or a caller-supplied source. A catalog entry names a byte range
by index; entries can be separate raw slices of a pack or decoded via a
callback. The engine does not interpret asset paths or pick codecs.

`asset_cache.h` owns the synchronous load, decode, and residency decisions:

1. Supply an immutable source and catalog, fixed cache storage, and scratch
   storage for encoded bytes if any entry has a decoder.
2. Acquire by catalog index. Success gives an immutable byte view and pins
   one reference. Copy into a correctly typed object if you need typed access.
3. Release each reference once. The entry stays cached until its slot is
   needed, and only unpinned entries can be displaced.

No allocation, background work, or GPU handles are required. The caller
owns the buffers and file lifetime. The stdio adapter accepts seekable files
up to 2 GiB minus one; a custom adapter can use larger offsets. A different
catalog or source requires a separate cache or explicit reinitialization
after releasing all views.

The room demo loads its level from disk through this interface. Halo uses
the same checked source for loading-picture headers and MCC resource payloads
and metadata. The reader can bind a file already opened by Halo, so it
doesn't need to know how Workshop and shared resources are resolved.

Halo's map streaming, decompression scheduling, predicted resources, and
texture and sound caches are in [`games/halo/assets/`](../../games/halo/assets/README.md).
Their Xbox ABI, format rules, and asynchronous request handling are not part
of the standalone cache. GPU uploads stay with the renderer backends.
