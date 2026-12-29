# chupa.engine

`engine/chupa` is the single dependency entry point for consumers of the
reusable Blood engine.

```blood
Package {
    name: "my_game"
    entry: "my_game.main"
    deps: [
        Dep {
            name: "chupa.engine"
            source: .Path { path: "../engine/chupa" }
            allow_ffi: true
        }
    ]
}
```

The package depends on every engine subpackage (`engine/math`,
`engine/serialization`, `engine/assets`, `engine/entities`, `engine/audio`,
`engine/input`, `engine/script`, `engine/physics`, `engine/simulation`,
`engine/render`, `engine/ai`, `engine/navigation`, `engine/network`,
`engine/platform`, `engine/state`, `engine/core`, `engine/memory`), so a
consumer addresses the public APIs directly by namespace:

- `chupa.math`, `chupa.core`, `chupa.memory`, `chupa.serialization`
- `chupa.assets` (records, catalogs, asset pipeline), `chupa.platform` (GLB,
  world catalog/files, KTX2)
- `chupa.entities` (datum pools, snapshots, scene graph), `chupa.state`
- `chupa.physics`, `chupa.ai`, `chupa.navigation`, `chupa.network`
- `chupa.render`, `chupa.animation`, `chupa.audio` (IMA/ADPCM, resampling, mixer)
- `chupa.input` (dead zones, action mapping)
- `chupa.simulation` (fixed-step world loop)
- `chupa.script` (bounded gameplay script VM)
- `chupa.engine` (version, capability mask, C ABI marker)

The engine's only external dependencies are the synchronous host services
listed in `engine/platform/HOST_SERVICES.md` and, for platform bridges,
`engine/platform/BACKENDS.md`. A Blood host declares those symbols in its own
package `ffi` list; the C ABI archive (`--engine-only --with-blood`) exposes
the `chupa_blood_*` export wrappers for C consumers.

`source_blood` consumes `chupa.engine` alongside `chupa.app` and its Halo
subpackages (`chupa.halo.*`). Neither the reusable engine nor the executable
depends on the `chupa.halo` compatibility archive.
