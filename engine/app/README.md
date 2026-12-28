# chupa.app — Blood-first application launcher

`engine/app` is the application bootstrap package for reusable Blood games. A
game's executable entry point is Blood `main`; it opens the window, owns the
frame loop and calls C/Objective-C platform connectors through the `AppHost`
service. C game modules are linked in as ABI connectors (`GameModule` +
`connector.h`) and can call back into the Blood engine through the generated
`chupa_engine.h` C ABI header.

- `host.blood` — `AppInput` + `AppHost` service (`chupa_app_*` C symbols,
  implemented by `engine/platform/app_host.m`; header `app_host.h`).
- `runtime.blood` — fixed-step `AppClock`/`FrameStep` catch-up policy.
- `game.blood` + `connector.h` — C game module connector contract
  (`chupa_game_create`, `chupa_game_tick`, `chupa_game_shutdown`).
- The C connector header for the engine itself is generated from the Blood
  package by `python3 tools/engine_header.py --output build/engine/chupa_engine.h`
  (also built by `ninja engine` with `--with-blood`).

`games/halo_blood/app` depends on `chupa.app` and launches a Blood `main`, using
`AppHost` and `AppClock` while platform backends stay C/Objective-C.
