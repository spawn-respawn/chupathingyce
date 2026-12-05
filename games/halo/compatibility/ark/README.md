# Project Ark compatibility mode

Ark is an experimental Halo 2 mode hosted by the Halo runtime. It remains
opt-in (`configure.py --ark` on 32-bit desktop Linux); the normal Halo and
standalone engine builds do not use it. It does not ship or download game
data. The existing [host file adapter](../../../../port/linux/src/ark_files.c)
looks for compatible local MCC files or a `maps_ark` directory. No Halo 2 data
is needed to build or play regular Halo.

Keep the mode-specific campaign, rules, and tag layouts here. The texture
chunk reader (`h2_texture_source.c`) and the PCM resampler in `h2_sound_codec.c`
are worth revisiting if another game needs the same operations. Extract those
operations, not MCC's container formats or the host mode's lifecycle.
