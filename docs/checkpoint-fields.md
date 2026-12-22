# Checkpoint field audit

After `ninja build/chupa`, run `python3 tools/checkpoint_fields.py --check` on macOS. Use `--write` to refresh or `--emit NAME` for a candidate field table. No generated source is used by the build.

Clang layout of the converted providers, including private rows. Candidates exclude the two-byte generation, explicit padding and unused fields. Counts do not include custom fields. These scalar candidates are not the final wire widths. The registered codecs also project reviewed nested fields and link handles; see [the migration ledger](native-state-migration.md#retiring-the-save-image).

| Row | Native bytes | Candidate bytes | Omitted | Requires custom review |
| --- | ---: | ---: | --- | --- |
| `particle_datum` | 112 | 110 | — | — |
| `contrail_datum` | 68 | 66 | — | — |
| `contrail_point_datum` | 56 | 54 | — | — |
| `particle_system_datum` | 344 | 80 | pad | physics_state: union particle_system_physics_state, types: struct particle_type[4] |
| `ps_particle_datum` | 128 | 70 | — | randomized_variables: struct particle_system_type_particle_state_interpolated_randomized_variables, transition_randomized_variables: struct particle_system_type_particle_state_interpolated_randomized_variables |
| `decal_datum` | 56 | 52 | unused_was_frames_remaining, unused | — |
| `flag_datum_prefix` | 5820 | 25 | pad5 | vertices: struct flag_vertex_datum[225], cells: struct flag_cell_datum[196] |
| `antenna_datum` | 700 | 24 | pad02 | vertices: struct antenna_vertex_datum[21] |
| `glow_datum` | 616 | 47 | pad3, pad6, pad24E | markers: struct object_marker[5], head_particle: struct glow_particle *, tail_particle: struct glow_particle * |
| `glow_particle` | 112 | 90 | — | next: struct glow_particle *, previous: struct glow_particle * |

## Candidate members in declaration order (bytes)

- `particle_datum`: flags (2), definition_index (4), object_index (4), node_index (2), state (1), local_player_index (1), last_rendered_frame_index (4), age (4), lifespan (4), frame_time (4), frame_span (4), sequence_index (2), frame_index (2), location (8), position (12), direction (12), translational_velocity (12), rotation (4), angular_velocity (4), radius (4), color (16)
- `contrail_datum`: flags (2), definition_index (4), object_index (4), attachment_index (2), density_function_index (2), density (4), sequence_index (2), frame_index (2), texture_offset_u (4), texture_offset_v (4), time_until_point (4), frame_time (4), expired_dt (4), contrail_point_counts (8), first_contrail_point_indices (16)
- `contrail_point_datum`: flags (1), state_index (1), time (4), delta (4), density (4), width (4), location (8), position (12), velocity (12), next_contrail_point_index (4)
- `particle_system_datum`: flags (4), definition_index (4), object_index (4), attachment_index (2), function_index (2), scale (4), location (8), position (12), velocity (12), color (16), lighting (12)
- `ps_particle_datum`: states_moving_forward (1), valid (1), next_particle_index (4), state_index (2), transition_state_index (2), time_left_in_state (4), state_length (4), location (8), position (12), velocity (12), axis (12), rotation (4), sprite_index (4)
- `decal_datum`: flags (2), cluster_index (2), layer (2), position (12), creation_time (4), sequence_index (1), sprite_index (1), bitmap_index (1), lifetime (4), decay_time (4), color (4), intensity (1), quad_count (2), definition_index (4), previous_decal_index (4), next_decal_index (4)
- `flag_datum_prefix`: noop (1), initialized (1), update_state (1), updates_since_last_render (2), object_index (4), definition_index (4), first_attachment (12)
- `antenna_datum`: initialized (1), disabled (1), updates_since_last_render (2), definition_index (4), object_index (4), last_attachment_location (12)
- `glow_datum`: initialized (1), number_of_markers (2), definition_index (4), bitmap_dimension (2), marker_order (10), total_time (4), marker_time_index (20), number_of_particles (2), accumulated_trailing_particle_generation_ticks (2)
- `glow_particle`: parent_marker_index (2), index (4), initial_angle (4), color (16), distance_to_object (4), initial_size (4), present_size (4), t (4), position (12), initial_velocity (12), present_velocity (12), ticks_in_existence (2), lifetime (2), flags (4), fade (4)
