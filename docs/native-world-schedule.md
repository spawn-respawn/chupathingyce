# Native Metal world schedule: parity constraints

The opaque lighting group has a native schedule; the rest of the view is
still ordered by `render_window` in `games/halo/render/render.c`. Keep the
compatibility path callable at the same points until each replacement has its
own parity coverage.

| Operation | Inputs and observable output |
| --- | --- |
| Sky and opaque objects | Establish scene color and depth before the BSP lightmap pass. Preserve model occlusion and the stencil used by subsequent passes. |
| BSP baked diffuse | Writes RGB illumination, alpha and depth with blending disabled and a less-or-equal depth test (`_rasterizer_environment_lightmaps_begin`). Bump/incident lighting, material tint, emission and the alpha test belong here where enabled. A surface rejected by the cutout must not write depth. |
| Shadow receivers | Run after baked diffuse and before dynamic diffuse. A receiver can attenuate both RGB and alpha; keep its depth and stencil tests. Do not apply the shadow to the later sum of baked and dynamic light. |
| Dynamic diffuse | Adds RGB into the surviving illumination using one/one blend at equal depth. Retain per-light saturation and target precision; do not sum in a higher precision temporary and clamp only after the last light. |
| Light and alpha-tested decals | Run before albedo. Keep the biased depth test and decal blend. An accepted alpha-tested decal writes stencil bit 1 (mask `2`), conditional on bit 0 being clear. |
| BSP albedo/detail | Runs at equal depth with no depth write. In normal mode the blend is destination color/zero: material RGB multiplies the existing destination RGB. Mode 5 stencil rejects either low stencil bit being set. With the specular mask enabled the pass also writes material alpha times destination alpha; otherwise RGB only. |
| Primary and secondary decals | Run after BSP albedo and before specular. They are not part of the light accumulator. |
| Dynamic specular, baked specular | Run in that order, adding RGB scaled by destination alpha. Keep the albedo pass's alpha available to both; do not route them through albedo multiplication. |
| Reflection mask, planar mirror, cubemap | The mask multiplies destination alpha by the lightmap-derived scale; planar and cube reflections consume that alpha for RGB blending. The sampled mirror target must already be complete. |
| Transparent BSP submission and ordinary fog | Queue transparent BSP groups in the existing draw order; apply atmosphere/planar fog to the opaque scene using its depth. Queued materials do not all share one fog or blend equation. |
| Transparent drains, water decals, detail objects | Preserve both transparent queue drains and the intervening water decals/detail objects. Keep compatibility flushes for non-BSP objects and effects. |
| Fog screen | Runs after the final transparent drain. Multipass density draws write **visibility**, not density, into scene alpha. Pass 0's fullscreen blend writes `A + (1−A) × transmittance`; pass 1 clears/rebuilds the mask and adds tinted fog scaled by `1−A`. Direct mode uses `fog + scene × transmittance` and doesn't write alpha. This is before lens flares and scene tone mapping. |

In the table, state is the stock normal drawing mode; debug modes and material
variants can select different states. Cross-check the equations and state in
`source/rasterizer/xbox/rasterizer_xbox_environment.c`,
`rasterizer_xbox_decals.c`, `rasterizer_xbox_environment_fog.c`, and
`rasterizer_set_stencil_mode` in `rasterizer_xbox.c` before expanding eligibility.

## First implementation slice

Split the combined native opaque shader into baked illumination and albedo/mask
variants. Encode them at the existing baked and albedo points against the same
scene attachments so legacy shadows, decals and dynamic lights can still run
in between. In particular, preserve the attachment's write/read quantization
and ordered blending rather than hiding the accumulator in the albedo shader.
Establish a pair of draws for each eligible surface selection: if native albedo
can't run, the existing legacy albedo pass must still finish the surface. Use
consistent projection and cutout inputs for depth equality across both paths.

The split runs on the existing single-sample BGRA8 scene target. Baked writes
bump alpha, then albedo multiplies the surviving destination alpha by the
detail/base/micro mask at equal depth. The baked pass still inherits the
object pass's stencil state through the compatibility bridge. Albedo uses
the explicit mode-5 stencil test. The preview exclusion is no longer needed;
both material previews still require explicit regression opt-in.

The fixed-tick Damnation `gameplay-native-world-lighting` fixture requires both
native material passes for the visible opaque BSP and confirms that every native
dynamic diffuse submission hits a surface with both passes. The Metal smoke
test also covers shadow attenuation before two additive lights, saturation, and
albedo stencil rejection.

## Native schedule ownership

For eligible opaque-preview views, `metal_world_render_opaque_lighting` owns
the pass order from baked illumination through albedo, including flare
occlusion, shadows, dynamic diffuse and the optional light/cutout decal pair.
Halo prepares visibility, then captures the bound scene color and packed
depth/stencil handles, logical viewport, clip transform, and the inherited
baked stencil state once for the view. Metal checks the attachment formats,
dimensions, sample count, and rate-map eligibility before any scheduled
submission. Native baked, shadow receivers, dynamic diffuse, and albedo
reuse that view descriptor. The shadow-map producer can still bind its own
temporary targets; returning to the scene preserves its color, depth and
stencil contents.

The scheduler does not interpret tags or query Xbox state. Halo now prepares
one ordered list of visible opaque draws for baked illumination and albedo.
Each entry describes geometry ranges, native texture handles and evaluated
material parameters. The Metal scheduler submits the list at both stages;
the old pass hooks still perform their state handoff, but skip the legacy
surface walk when the native list finishes. Halo still owns visibility,
breakable-surface checks and tag interpretation. Models, decals, and other
pass callbacks are unchanged.

The list uses bounded view-local storage and is never retained by Metal. An
unsupported material makes the view use the existing mixed submission path.
If a backend draw rejects a prepared list, Metal stops at that draw; the
compatibility walker skips the already-encoded prefix rather than replaying
it. Map formats are unchanged.

The gameplay fixtures require exactly one native schedule in the opt-in view
and complete list submission for both passes. The smoke executable also checks
pass order with and without decals, and rejection of invalid scene inputs.

## BSP resource lifetime

Metal owns the BSP texture cache and opaque material bindings. The Halo
adapter resolves tags, palettes, and map offsets and supplies a loader for
each authored bitmap. A cache hit returns the existing native texture; the
opaque draw list carries a material handle instead of seven texture handles.
The backend drops the bindings and releases the textures together on BSP
unload. Metal's command buffers retain resources for in-flight draws.

Opaque material preparation now runs in the existing BSP-load hook rather
than in the visibility walk. Unsupported or over-budget entries stay on
the reference path. The adapter also rejects a prepared binding if its
lightmap changes. GPU allocated bytes, preload and live texture counts, and
the existing conservative 32 MiB upload charge are reported separately.
The BSP load now also prepares supported authored light, reflection, fog,
shadow-fade, transparent, and water textures. The sealed cache cannot invoke
the loader after BSP load. Missing or over-budget resources fall back and
are counted at capture. Generated resources (including the water ripple
target and shadow maps), light gels and attenuation still come from the
compatibility renderer. Compression and asynchronous preparation are separate
follow-ups.

For the native view, the schedule now continues through color decals,
dynamic and baked specular, reflection mask, mirror, cube reflection,
transparent queueing, and then opaque fog. Opaque fog reuses the explicit
draw list, with the legacy traversal handling any suffix Metal rejects.
Lights, deferred transparency and reflections still use per-pass adapters;
legacy models, decals and effects are not replaced. Fog screen stays after
both transparent drains.
