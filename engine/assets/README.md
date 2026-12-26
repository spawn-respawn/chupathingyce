# Asset loading

`asset_source.h` provides an exact, bounds-checked read interface over a
file, memory, or a caller-supplied source. A catalog entry names a byte range
by index; entries can be separate raw slices of a pack or decoded via a
callback. The engine does not interpret asset paths or pick codecs. `resource.blood`
provides typed generation-aware handles, validated records, checked spans and
binary-search catalog lookup for Blood-native consumers.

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

The converted shell binds native file handles with `chupa_asset_file_source`
so legacy path redirects cannot intercept host paths. Each CHB1 bank becomes
an independent memory source after size and SHA-256 verification. A legacy
read cannot span two banks. The GLB host importer uses the same checked reader;
`chupa_glb_source` accepts an offset and length within a larger source. Use
`chupa_glb_memory` directly for an already resident byte view to avoid a copy.
Neither path changes the binary layout of the payload.

The room demo loads its level from disk through this interface. Halo uses
the same checked source for loading-picture headers and MCC resource payloads
and metadata. The reader can bind a file already opened by Halo, so it
doesn't need to know how Workshop and shared resources are resolved.

Halo's map streaming, decompression scheduling, predicted resources, and
texture and sound caches are in [`games/halo/assets/`](../../games/halo/assets/README.md).
Their Xbox ABI, format rules, and asynchronous request handling are not part
of the standalone cache. GPU uploads stay with the renderer backends.
