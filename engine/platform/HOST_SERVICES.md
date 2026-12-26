# Engine host services

This is the frozen boundary between the reusable Blood engine and the
host/platform. `engine/platform/host_services.json` is canonical;
`python3 tools/engine_boundaries.py --check` fails on any added, removed or
changed service, signature, package symbol list, or C symbol.

Rules for host implementations:

- Services are synchronous. A call returns before the engine resumes.
- Callback/context pairs are opaque integers supplied by the caller; the
  host invokes them only during the call that received them.
- Slices (`[T]`) are borrowed for the duration of the call only. The host
  must not retain pointers.
- Out-parameters (`mut out: [T]`) are caller-owned and may be written only
  on success.
- The engine never stores host handles in global state; the host owns every
  allocation and lifecycle behind the opaque handles.
- `ffi` symbol lists must match this file. `chupa_host_*` symbols are
  imports; `chupa_blood_*` and `chupa_engine_*` symbols are C ABI exports.

Totals: 19 services, 50 host imports, 186 exports, 20 packages.

## Platform bridge decision

The backend decision is recorded in [BACKENDS.md](BACKENDS.md): the engine
keeps these synchronous host services backend-neutral, and the concrete
window/input/renderer/audio bridges stay behind the documented C ABI
headers rather than being reimplemented in Blood.

## Services

### `AppHost`

`engine/app/host.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `open_window` | `chupa_app_open_window` | `title: [u8], width: u32, height: u32, hidden: bool` | `u64` |
| `close_window` | `chupa_app_close_window` | `host: u64` | `()` |
| `renderer_open` | `chupa_app_renderer_open` | `host: u64, scene: [chupa.platform.GlbScene], readback: bool` | `u64` |
| `renderer_draw` | `chupa_app_renderer_draw` | `renderer: u64, eye_x: f32, eye_y: f32, eye_z: f32, yaw: f32, pitch: f32, fov: f32, near_z: f32, far_z: f32, poses: [chupa.render.SubDrawPose]` | `bool` |
| `renderer_capture` | `chupa_app_renderer_capture` | `renderer: u64, eye_x: f32, eye_y: f32, eye_z: f32, yaw: f32, pitch: f32, fov: f32, near_z: f32, far_z: f32, poses: [chupa.render.SubDrawPose], path: [u8]` | `bool` |
| `renderer_close` | `chupa_app_renderer_close` | `renderer: u64` | `()` |
| `now_ns` | `chupa_app_now_ns` | `` | `u64` |
| `yield_ms` | `chupa_app_yield_ms` | `milliseconds: u32` | `()` |
| `poll_input` | `chupa_app_poll_input` | `mut out: [AppInput]` | `()` |
| `audio_open` | `chupa_app_audio_open` | `` | `bool` |
| `audio_stream` | `chupa_app_audio_stream` | `rate: u32, channels: u32` | `u64` |
| `audio_play` | `chupa_app_audio_play` | `stream: u64, pcm: [i16]` | `bool` |
| `audio_close` | `chupa_app_audio_close` | `handle: u64` | `()` |
| `audio_device_close` | `chupa_app_audio_device_close` | `` | `()` |

### `AssetCallbacks`

`engine/assets/asset_cache.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `read` | `chupa_host_assets_read_at_raw` | `callback: u64, context: u64, offset: u64, destination: u64, bytes: u64` | `bool` |
| `decode` | `chupa_host_assets_decode_raw` | `callback: u64, encoded: u64, encoded_bytes: u64, decoded: u64, decoded_bytes: u64` | `bool` |

### `AssetRead`

`engine/assets/media.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `read` | `chupa_host_assets_media_read` | `token: u64, offset: u64, mut out: [u8]` | `bool` |

### `BehaviorHost`

`engine/ai/behavior.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `tick` | `chupa_host_ai_behavior_tick` | `callback: u64, context: u64, node: u32, leaf: u32` | `u32` |
| `cancel` | `chupa_host_ai_behavior_cancel` | `callback: u64, context: u64, node: u32, leaf: u32` | `()` |
| `relevant` | `chupa_host_ai_behavior_relevant` | `callback: u64, context: u64, node: u32` | `bool` |

### `Bsp2dHost`

`engine/physics/bsp2d_query.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `read` | `chupa_host_physics_bsp2d_read` | `callback: u64, context: u64, index: u64, mut out: [Bsp2dNode]` | `bool` |

### `CatalogFiles`

`engine/platform/world_catalog.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `open` | `chupa_host_catalog_open` | `token: u64, name: [u8], limit: u64` | `u64` |
| `size` | `chupa_host_catalog_size` | `token: u64, handle: u64` | `u64` |
| `read` | `chupa_host_catalog_read` | `token: u64, handle: u64, offset: u64, mut out: [u8]` | `u64` |
| `close` | `chupa_host_catalog_close` | `token: u64, handle: u64` | `()` |

### `DatumCodecHost`

`engine/entities/datum_checkpoint.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `encode` | `chupa_host_entities_codec_encode` | `callback: u64, wire: u64, payload: u64` | `bool` |
| `decode` | `chupa_host_entities_codec_decode` | `callback: u64, payload: u64, wire: u64` | `bool` |

### `GameModule`

`engine/app/game.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `create` | `chupa_game_create` | `host: u64` | `u64` |
| `tick` | `chupa_game_tick` | `instance: u64, seconds: f64` | `i32` |
| `shutdown` | `chupa_game_shutdown` | `instance: u64` | `()` |

### `GlbHost`

`engine/platform/glb.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `stb_measure` | `chupa_host_glb_stb_measure` | `bytes: [u8], limit_pixels: u64, mut meta: [u64]` | `bool` |
| `stb_decode` | `chupa_host_glb_stb_decode_into` | `bytes: [u8], width: u64, height: u64, dest: u64` | `bool` |
| `ktx2_decode` | `chupa_host_glb_ktx2_decode` | `token: u64, image: u32, bytes: [u8], mut meta: [u64]` | `bool` |
| `ktx2_release` | `chupa_host_glb_ktx2_release` | `ptr: u64` | `()` |

### `HashInspect`

`engine/memory/hash_probe.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `inspect` | `chupa_host_memory_hash_inspect` | `callback: u64, context: u64, index: u64` | `u32` |

### `IntentHost`

`engine/ai/intent.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `execute` | `chupa_host_ai_intent_execute` | `callback: u64, context: u64, intent_addr: u64, mut out: [IntentResult]` | `()` |

### `MediaAssetReadHost`

`engine/assets/media.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `read` | `chupa_host_media_asset_read` | `source_addr: u64, offset: u64, out_addr: u64, bytes: u64` | `bool` |

### `SortCompare`

`engine/core/sort.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `after` | `chupa_host_core_sort_after` | `callback: u64, context: u64, left: u64, right: u64` | `bool` |

### `StateHost`

`engine/state/registry.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `save` | `chupa_host_state_save` | `callback: u64, context: u64, out_addr: u64, capacity: u64` | `u64` |
| `stage` | `chupa_host_state_stage` | `callback: u64, context: u64, data: u64, bytes: u64` | `bool` |
| `publish` | `chupa_host_state_publish` | `callback: u64, context: u64` | `()` |
| `validate` | `chupa_host_state_validate` | `callback: u64, context: u64` | `bool` |

### `SurfaceClearHost`

`engine/navigation/surface_navigation.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `clear` | `chupa_host_surface_segment_clear` | `callback: u64, context: u64, ax: f32, ay: f32, az: f32, ap: u32, bx: f32, by: f32, bz: f32, bp: u32` | `bool` |

### `SurfaceJobsClearHost`

`engine/navigation/surface_navigation.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `clear` | `chupa_host_surface_jobs_clear` | `callback: u64, context: u64, client: u32, token: u64, ax: f32, ay: f32, az: f32, ap: u32, bx: f32, by: f32, bz: f32, bp: u32` | `bool` |

### `SurfaceReadHost`

`engine/navigation/surface_navigation.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `read` | `chupa_host_surface_read_polygon` | `callback: u64, context: u64, index: u32, mut out: [SnPolygon]` | `i32` |

### `TraversalHost`

`engine/ai/traversal.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `availability` | `chupa_host_ai_traversal_availability` | `callback: u64, context: u64, traversal_id: u32, source: u32, destination: u32` | `u32` |
| `reserve` | `chupa_host_ai_traversal_reserve` | `callback: u64, context: u64, traversal_id: u32, source: u32, destination: u32, mut out: [u64]` | `u32` |
| `execute` | `chupa_host_ai_traversal_execute` | `callback: u64, context: u64, traversal_id: u32, source: u32, destination: u32, reservation_id: u64` | `u32` |
| `release` | `chupa_host_ai_traversal_release` | `callback: u64, context: u64, traversal_id: u32, reservation_id: u64, reason: u32` | `()` |

### `WorldVisit`

`engine/platform/world_catalog.blood`

| Function | C symbol | Parameters | Returns |
| --- | --- | --- | --- |
| `visit` | `chupa_host_world_visit` | `token: u64, handle: u64, kind: u32, id: [u8], materials: u64` | `bool` |

## Host imports

Every `chupa_host_*` symbol declared by an engine package:

- `chupa_app_audio_close`
- `chupa_app_audio_device_close`
- `chupa_app_audio_open`
- `chupa_app_audio_play`
- `chupa_app_audio_stream`
- `chupa_app_close_window`
- `chupa_app_now_ns`
- `chupa_app_open_window`
- `chupa_app_poll_input`
- `chupa_app_renderer_capture`
- `chupa_app_renderer_close`
- `chupa_app_renderer_draw`
- `chupa_app_renderer_open`
- `chupa_app_yield_ms`
- `chupa_game_create`
- `chupa_game_shutdown`
- `chupa_game_tick`
- `chupa_host_ai_behavior_cancel`
- `chupa_host_ai_behavior_relevant`
- `chupa_host_ai_behavior_tick`
- `chupa_host_ai_intent_execute`
- `chupa_host_ai_traversal_availability`
- `chupa_host_ai_traversal_execute`
- `chupa_host_ai_traversal_release`
- `chupa_host_ai_traversal_reserve`
- `chupa_host_assets_decode_raw`
- `chupa_host_assets_media_read`
- `chupa_host_assets_read_at_raw`
- `chupa_host_catalog_close`
- `chupa_host_catalog_open`
- `chupa_host_catalog_read`
- `chupa_host_catalog_size`
- `chupa_host_core_sort_after`
- `chupa_host_entities_codec_decode`
- `chupa_host_entities_codec_encode`
- `chupa_host_glb_ktx2_decode`
- `chupa_host_glb_ktx2_release`
- `chupa_host_glb_stb_decode_into`
- `chupa_host_glb_stb_measure`
- `chupa_host_media_asset_read`
- `chupa_host_memory_hash_inspect`
- `chupa_host_physics_bsp2d_read`
- `chupa_host_state_publish`
- `chupa_host_state_save`
- `chupa_host_state_stage`
- `chupa_host_state_validate`
- `chupa_host_surface_jobs_clear`
- `chupa_host_surface_read_polygon`
- `chupa_host_surface_segment_clear`
- `chupa_host_world_visit`

## C ABI exports

Every non-host symbol exported by an engine package:

- `chupa_blood_ai_aim_error_degrees`
- `chupa_blood_ai_behavior_begin`
- `chupa_blood_ai_behavior_cancel`
- `chupa_blood_ai_behavior_intent_cancel`
- `chupa_blood_ai_behavior_intent_emit`
- `chupa_blood_ai_behavior_intent_reevaluate`
- `chupa_blood_ai_behavior_intent_state_init`
- `chupa_blood_ai_behavior_intent_step`
- `chupa_blood_ai_behavior_reevaluate`
- `chupa_blood_ai_behavior_step`
- `chupa_blood_ai_behavior_validate`
- `chupa_blood_ai_claims_acquire`
- `chupa_blood_ai_claims_held_by_other`
- `chupa_blood_ai_claims_release`
- `chupa_blood_ai_claims_release_owner`
- `chupa_blood_ai_claims_reset`
- `chupa_blood_ai_fire_control_step`
- `chupa_blood_ai_intent_append`
- `chupa_blood_ai_intent_begin`
- `chupa_blood_ai_intent_execute`
- `chupa_blood_ai_intent_rollback`
- `chupa_blood_ai_rng32_bounded`
- `chupa_blood_ai_rng32_next`
- `chupa_blood_ai_rng32_seed`
- `chupa_blood_ai_traversal_begin`
- `chupa_blood_ai_traversal_cancel`
- `chupa_blood_ai_traversal_step`
- `chupa_blood_ai_traversal_target_node`
- `chupa_blood_ai_utility_config_valid`
- `chupa_blood_ai_utility_curve_evaluate`
- `chupa_blood_ai_utility_curve_valid`
- `chupa_blood_ai_utility_hysteresis`
- `chupa_blood_ai_utility_select`
- `chupa_blood_ai_utility_selector_init`
- `chupa_blood_ai_utility_weighted`
- `chupa_blood_animation_clip_valid`
- `chupa_blood_animation_pose_attachment`
- `chupa_blood_animation_pose_sample`
- `chupa_blood_animation_quaternion_blend`
- `chupa_blood_assets_cache_acquire`
- `chupa_blood_assets_cache_init`
- `chupa_blood_assets_cache_release`
- `chupa_blood_assets_ktx2`
- `chupa_blood_assets_read`
- `chupa_blood_assets_wave`
- `chupa_blood_audio_ima_expand`
- `chupa_blood_audio_ima_quantize`
- `chupa_blood_audio_lerp`
- `chupa_blood_audio_sinc_weight`
- `chupa_blood_audio_xbox_adpcm_decode_block`
- `chupa_blood_core_counter_seconds`
- `chupa_blood_core_fixed_step_ticks`
- `chupa_blood_core_sort`
- `chupa_blood_core_vblank_cadence`
- `chupa_blood_core_vblank_until_tick`
- `chupa_blood_entities_bind`
- `chupa_blood_entities_datum_delete`
- `chupa_blood_entities_datum_get`
- `chupa_blood_entities_datum_init`
- `chupa_blood_entities_datum_new`
- `chupa_blood_entities_datum_new_at`
- `chupa_blood_entities_datum_reset`
- `chupa_blood_entities_datum_restore`
- `chupa_blood_entities_datum_save`
- `chupa_blood_entities_datum_scan`
- `chupa_blood_entities_datum_stage`
- `chupa_blood_entities_find`
- `chupa_blood_entities_insert`
- `chupa_blood_entities_pool_init`
- `chupa_blood_entities_remove`
- `chupa_blood_glb_free_motion`
- `chupa_blood_glb_free_scene`
- `chupa_blood_glb_memory_images`
- `chupa_blood_input_key_axis`
- `chupa_blood_input_mouse_delta`
- `chupa_blood_math_ceil_log2_u32`
- `chupa_blood_math_convex_clip3`
- `chupa_blood_math_floor_log2_u32`
- `chupa_blood_math_isqrt_nearest_u32`
- `chupa_blood_math_lcg32_advance`
- `chupa_blood_math_lcg32_next_u16_packed`
- `chupa_blood_math_mat3_apply`
- `chupa_blood_math_mat3_determinant`
- `chupa_blood_math_mat3_inverse`
- `chupa_blood_math_mat3_transpose`
- `chupa_blood_math_matrix4_product`
- `chupa_blood_math_sphere_query`
- `chupa_blood_math_transform3_compose`
- `chupa_blood_math_transform3_inverse`
- `chupa_blood_math_transform3_inverse_point`
- `chupa_blood_math_transform3_inverse_vector`
- `chupa_blood_math_transform3_point`
- `chupa_blood_math_transform3_vector`
- `chupa_blood_media_bitmap_catalog_ktx2`
- `chupa_blood_media_bitmap_close`
- `chupa_blood_media_bitmap_find`
- `chupa_blood_media_bitmap_read`
- `chupa_blood_media_sample_catalog_wave`
- `chupa_blood_media_sample_close`
- `chupa_blood_media_sample_find`
- `chupa_blood_media_sample_read`
- `chupa_blood_media_texture_ktx2`
- `chupa_blood_memory_arena_allocate`
- `chupa_blood_memory_arena_rewind`
- `chupa_blood_memory_block_allocate`
- `chupa_blood_memory_block_free`
- `chupa_blood_memory_block_get`
- `chupa_blood_memory_block_resize`
- `chupa_blood_memory_blocks_compact`
- `chupa_blood_memory_blocks_init`
- `chupa_blood_memory_byte_queue_free`
- `chupa_blood_memory_byte_queue_read`
- `chupa_blood_memory_byte_queue_size`
- `chupa_blood_memory_byte_queue_write`
- `chupa_blood_memory_fixed_array_erase`
- `chupa_blood_memory_fixed_array_resize`
- `chupa_blood_memory_hash_probe`
- `chupa_blood_memory_hash_should_backshift`
- `chupa_blood_navigation_begin`
- `chupa_blood_navigation_result`
- `chupa_blood_navigation_step`
- `chupa_blood_network_voice_jitter_count`
- `chupa_blood_network_voice_jitter_put`
- `chupa_blood_network_voice_jitter_reset`
- `chupa_blood_network_voice_jitter_take`
- `chupa_blood_physics_bsp2d_query`
- `chupa_blood_physics_bsp_raycast`
- `chupa_blood_physics_bsp_sweep`
- `chupa_blood_physics_bsp_valid`
- `chupa_blood_physics_convex_edge_region`
- `chupa_blood_physics_convex_line_edge`
- `chupa_blood_physics_ground_query`
- `chupa_blood_physics_room_move`
- `chupa_blood_physics_walker_step`
- `chupa_blood_render_bc_decode`
- `chupa_blood_render_frame_begin`
- `chupa_blood_render_frame_color`
- `chupa_blood_render_frame_particle`
- `chupa_blood_render_frame_shadow`
- `chupa_blood_render_frustum_build`
- `chupa_blood_render_perspective_from_crop`
- `chupa_blood_render_perspective_matrix`
- `chupa_blood_render_submission_populate`
- `chupa_blood_render_submission_validate`
- `chupa_blood_render_texel_decode`
- `chupa_blood_render_view_box_overlaps_sphere`
- `chupa_blood_render_view_classify_sphere`
- `chupa_blood_render_view_project`
- `chupa_blood_serialization_crc32_begin`
- `chupa_blood_serialization_crc32_update`
- `chupa_blood_serialization_schema_decode`
- `chupa_blood_serialization_schema_encode`
- `chupa_blood_sim_encounter_blocks`
- `chupa_blood_sim_encounter_step`
- `chupa_blood_sim_pose`
- `chupa_blood_sim_spawn`
- `chupa_blood_sim_tick`
- `chupa_blood_state_init`
- `chupa_blood_state_publish`
- `chupa_blood_state_restore`
- `chupa_blood_state_save`
- `chupa_blood_state_stage`
- `chupa_blood_stick_dead_zone`
- `chupa_blood_surface_build_begin`
- `chupa_blood_surface_build_step`
- `chupa_blood_surface_component`
- `chupa_blood_surface_jobs_active`
- `chupa_blood_surface_jobs_cancel`
- `chupa_blood_surface_jobs_refresh`
- `chupa_blood_surface_jobs_reset`
- `chupa_blood_surface_jobs_status`
- `chupa_blood_surface_jobs_step`
- `chupa_blood_surface_jobs_submit`
- `chupa_blood_surface_jobs_take`
- `chupa_blood_surface_jump_candidate`
- `chupa_blood_surface_project`
- `chupa_blood_surface_project_below`
- `chupa_blood_surface_project_near`
- `chupa_blood_surface_query_begin`
- `chupa_blood_surface_query_result`
- `chupa_blood_surface_query_step`
- `chupa_blood_surface_route_current`
- `chupa_blood_surface_route_straighten`
- `chupa_blood_surface_route_straighten_checked`
- `chupa_blood_world_load`
- `chupa_engine_abi_version`

## Packages

| Package file | Name | Entry | Symbols |
| --- | --- | --- | ---: |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/ai/package.blood` | `chupa_ai_blood` | `chupa.ai` | 43 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/animation/package.blood` | `chupa_animation_blood` | `chupa.animation` | 4 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/app/package.blood` | `chupa.app` | `chupa.app` | 17 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/assets/package.blood` | `chupa_assets_blood` | `chupa.assets` | 19 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/audio/package.blood` | `chupa_audio_blood` | `chupa.audio` | 5 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/chupa/package.blood` | `chupa.engine` | `chupa.engine` | 219 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/core/package.blood` | `chupa_core_blood` | `chupa.core` | 6 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/entities/package.blood` | `chupa_entities_blood` | `chupa.entities` | 17 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/input/package.blood` | `chupa_input_blood` | `chupa.input` | 3 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/math/package.blood` | `chupa_math_blood` | `chupa.math` | 18 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/memory/package.blood` | `chupa_memory_blood` | `chupa.memory` | 17 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/navigation/package.blood` | `chupa_navigation_blood` | `chupa.navigation` | 27 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/network/package.blood` | `chupa_network_blood` | `chupa.network` | 4 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/physics/package.blood` | `chupa_physics_blood` | `chupa.physics` | 10 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/platform/package.blood` | `chupa_platform_blood` | `chupa.platform` | 13 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/render/package.blood` | `chupa_render_blood` | `chupa.render` | 14 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/script/package.blood` | `chupa_script_blood` | `chupa.script` | 0 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/serialization/package.blood` | `chupa_serialization_blood` | `chupa.serialization` | 4 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/simulation/package.blood` | `chupa_simulation_blood` | `chupa.simulation` | 5 |
| `/Users/noahlopez/Development/Github/chupathingyce/engine/state/package.blood` | `chupa_state_blood` | `chupa.state` | 9 |
