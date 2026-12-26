/* distributed_stubs.c: what distributed_messages_fuzz.c does not need of the
rest of the game: no map loaded, no objects made or deleted, no sound, HUD
or effect. Made from the link's missing symbols: a function answering 0, one
answering a pointer a zeroed block (no tag, an empty scenario), one
answering a real 0. One the handlers need an answer from is in the harness. */

static long long distributed_stubs_zero[65536];

int32_t D3DDevice_SetRenderState_BackFillMode(void);
int32_t D3DDevice_SetRenderState_BackFillMode(void) { return 0; }
int32_t D3DDevice_SetRenderState_CullMode(void);
int32_t D3DDevice_SetRenderState_CullMode(void) { return 0; }
int32_t D3DDevice_SetRenderState_Deferred(void);
int32_t D3DDevice_SetRenderState_Deferred(void) { return 0; }
int32_t D3DDevice_SetRenderState_DoNotCullUncompressed(void);
int32_t D3DDevice_SetRenderState_DoNotCullUncompressed(void) { return 0; }
int32_t D3DDevice_SetRenderState_Dxt1NoiseEnable(void);
int32_t D3DDevice_SetRenderState_Dxt1NoiseEnable(void) { return 0; }
int32_t D3DDevice_SetRenderState_EdgeAntiAlias(void);
int32_t D3DDevice_SetRenderState_EdgeAntiAlias(void) { return 0; }
int32_t D3DDevice_SetRenderState_FillMode(void);
int32_t D3DDevice_SetRenderState_FillMode(void) { return 0; }
int32_t D3DDevice_SetRenderState_FogColor(void);
int32_t D3DDevice_SetRenderState_FogColor(void) { return 0; }
int32_t D3DDevice_SetRenderState_FrontFace(void);
int32_t D3DDevice_SetRenderState_FrontFace(void) { return 0; }
int32_t D3DDevice_SetRenderState_LineWidth(void);
int32_t D3DDevice_SetRenderState_LineWidth(void) { return 0; }
int32_t D3DDevice_SetRenderState_LogicOp(void);
int32_t D3DDevice_SetRenderState_LogicOp(void) { return 0; }
int32_t D3DDevice_SetRenderState_MultiSampleAntiAlias(void);
int32_t D3DDevice_SetRenderState_MultiSampleAntiAlias(void) { return 0; }
int32_t D3DDevice_SetRenderState_MultiSampleMask(void);
int32_t D3DDevice_SetRenderState_MultiSampleMask(void) { return 0; }
int32_t D3DDevice_SetRenderState_MultiSampleType(void);
int32_t D3DDevice_SetRenderState_MultiSampleType(void) { return 0; }
int32_t D3DDevice_SetRenderState_NormalizeNormals(void);
int32_t D3DDevice_SetRenderState_NormalizeNormals(void) { return 0; }
int32_t D3DDevice_SetRenderState_OcclusionCullEnable(void);
int32_t D3DDevice_SetRenderState_OcclusionCullEnable(void) { return 0; }
int32_t D3DDevice_SetRenderState_PSTextureModes(void);
int32_t D3DDevice_SetRenderState_PSTextureModes(void) { return 0; }
int32_t D3DDevice_SetRenderState_RopZCmpAlwaysRead(void);
int32_t D3DDevice_SetRenderState_RopZCmpAlwaysRead(void) { return 0; }
int32_t D3DDevice_SetRenderState_RopZRead(void);
int32_t D3DDevice_SetRenderState_RopZRead(void) { return 0; }
int32_t D3DDevice_SetRenderState_ShadowFunc(void);
int32_t D3DDevice_SetRenderState_ShadowFunc(void) { return 0; }
int32_t D3DDevice_SetRenderState_Simple(void);
int32_t D3DDevice_SetRenderState_Simple(void) { return 0; }
int32_t D3DDevice_SetRenderState_StencilCullEnable(void);
int32_t D3DDevice_SetRenderState_StencilCullEnable(void) { return 0; }
int32_t D3DDevice_SetRenderState_StencilEnable(void);
int32_t D3DDevice_SetRenderState_StencilEnable(void) { return 0; }
int32_t D3DDevice_SetRenderState_StencilFail(void);
int32_t D3DDevice_SetRenderState_StencilFail(void) { return 0; }
int32_t D3DDevice_SetRenderState_TextureFactor(void);
int32_t D3DDevice_SetRenderState_TextureFactor(void) { return 0; }
int32_t D3DDevice_SetRenderState_TwoSidedLighting(void);
int32_t D3DDevice_SetRenderState_TwoSidedLighting(void) { return 0; }
int32_t D3DDevice_SetRenderState_VertexBlend(void);
int32_t D3DDevice_SetRenderState_VertexBlend(void) { return 0; }
int32_t D3DDevice_SetRenderState_YuvEnable(void);
int32_t D3DDevice_SetRenderState_YuvEnable(void) { return 0; }
int32_t D3DDevice_SetRenderState_ZBias(void);
int32_t D3DDevice_SetRenderState_ZBias(void) { return 0; }
int32_t D3DDevice_SetRenderState_ZEnable(void);
int32_t D3DDevice_SetRenderState_ZEnable(void) { return 0; }
int32_t biped_stop_limp_body_physics(void);
int32_t biped_stop_limp_body_physics(void) { return 0; }
int32_t breakable_surface_extant(void);
int32_t breakable_surface_extant(void) { return 0; }
int32_t breakable_surface_port_break(void);
int32_t breakable_surface_port_break(void) { return 0; }
int32_t build_message_header(void);
int32_t build_message_header(void) { return 0; }
void ce_replay_check_tick(void);
void ce_replay_check_tick(void) { }
int32_t ce_session_active(void);
int32_t ce_session_active(void) { return 0; }
void ce_session_tick(void);
void ce_session_tick(void) { }
int32_t chat_bridge_message(void);
int32_t chat_bridge_message(void) { return 0; }
int32_t chat_bridge_lobby_message(void);
int32_t chat_bridge_lobby_message(void) { return 0; }
int32_t opence_wire_lobby_message(void);
int32_t opence_wire_lobby_message(void) { return 0; }
int32_t network_game_is_active(void);
int32_t network_game_is_active(void) { return 0; }
int32_t network_game_is_splitscreen_local(void);
int32_t network_game_is_splitscreen_local(void) { return 0; }
void opence_wire_shield_look_heard(int allowed);
void opence_wire_shield_look_heard(int allowed) { (void)allowed; }
void opence_wire_shield_look_new_game(void);
void opence_wire_shield_look_new_game(void) { }
int32_t chat_host_console_notice(void);
int32_t chat_host_console_notice(void) { return 0; }
int32_t chat_host_notice_to_machine(void);
int32_t chat_host_notice_to_machine(void) { return 0; }
int32_t chat_host_announce(void);
int32_t chat_host_announce(void) { return 0; }
int32_t cinematic_can_be_skipped(void);
int32_t cinematic_can_be_skipped(void) { return 0; }
int32_t cinematic_in_progress(void);
int32_t cinematic_in_progress(void) { return 0; }
int32_t cinematic_set_title_delayed(void);
int32_t cinematic_set_title_delayed(void) { return 0; }
int32_t cinematic_show_letterbox(void);
int32_t cinematic_show_letterbox(void) { return 0; }
int32_t cinematic_start(void);
int32_t cinematic_start(void) { return 0; }
int32_t cinematic_stop(void);
int32_t cinematic_stop(void) { return 0; }
int32_t collision_model_instance_new(void);
int32_t collision_model_instance_new(void) { return 0; }
int32_t collision_model_test_pill(void);
int32_t collision_model_test_pill(void) { return 0; }
int32_t collision_model_test_vector(void);
int32_t collision_model_test_vector(void) { return 0; }
int32_t collision_test_vector(void);
int32_t collision_test_vector(void) { return 0; }
int32_t conduct_input_active(void);
int32_t conduct_input_active(void) { return 0; }
int32_t config_boolean(void);
int32_t config_boolean(void) { return 0; }
char const *config_string(void);
char const *config_string(void) { return ""; }
int32_t config_integer(void);
int32_t config_integer(void) { return 0; }
int32_t coop_enemies_new_game(void);
int32_t coop_enemies_new_game(void) { return 0; }
int32_t coop_enemies_reset(void);
int32_t coop_enemies_reset(void) { return 0; }
int32_t coop_enemies_update(void);
int32_t coop_enemies_update(void) { return 0; }
int32_t coop_spectate_nothing_to_watch(void);
int32_t coop_spectate_nothing_to_watch(void) { return 0; }
int32_t coop_spectate_reset(void);
int32_t coop_spectate_reset(void) { return 0; }
int32_t coop_spectate_watching_rider(void);
int32_t coop_spectate_watching_rider(void) { return 0; }
int32_t damage_data_new(void);
int32_t damage_data_new(void) { return 0; }
int32_t damage_get_network_state(void);
int32_t damage_get_network_state(void) { return 0; }
int32_t damage_kill_object_for_player(void);
int32_t damage_kill_object_for_player(void) { return 0; }
int32_t damage_replay_aftermath(void);
int32_t damage_replay_aftermath(void) { return 0; }
int32_t damage_replay_kill(void);
int32_t damage_replay_kill(void) { return 0; }
int32_t damage_replay_player_effect(void);
int32_t damage_replay_player_effect(void) { return 0; }
int32_t damage_replay_static(void);
int32_t damage_replay_static(void) { return 0; }
int32_t damage_set_network_state(void);
int32_t damage_set_network_state(void) { return 0; }
/* (network_coop.c's play-once sounds: a host that draws, not a dedicated
server, so they are resent as before) */
unsigned char debug_no_drawing;
int32_t dedicated_server_active(void);
int32_t dedicated_server_active(void) { return 0; }
int32_t delta_legacy_announce(void);
int32_t delta_legacy_announce(void) { return 0; }
int32_t delta_peer_game_machine_identity_text(void);
int32_t delta_peer_game_machine_identity_text(void) { return 0; }
int32_t delta_peer_game_machine_platform(void);
int32_t delta_peer_game_machine_platform(void) { return 0; }
int32_t delta_peer_game_objects_clients(void);
int32_t delta_peer_game_objects_clients(void) { return 0; }
int32_t delta_peer_game_objects_ready(void);
int32_t delta_peer_game_objects_ready(void) { return 0; }
int32_t delta_peer_game_send_object_names(void);
int32_t delta_peer_game_send_object_names(void) { return 0; }
int32_t delta_peer_game_send_unit_vitals(void);
int32_t delta_peer_game_send_unit_vitals(void) { return 0; }
int32_t delta_peer_game_set_objects_client(void);
int32_t delta_peer_game_set_objects_client(void) { return 0; }
int32_t device_group_network_get(void);
int32_t device_group_network_get(void) { return 0; }
int32_t device_group_network_set(void);
int32_t device_group_network_set(void) { return 0; }
int32_t device_port_set_state(void);
int32_t device_port_set_state(void) { return 0; }
int32_t director_camera_scripted(void);
int32_t director_camera_scripted(void) { return 0; }
int32_t director_script_camera(void);
int32_t director_script_camera(void) { return 0; }
int32_t effect_delete(void);
int32_t effect_delete(void) { return 0; }
int32_t find_netgame_flag(void);
int32_t find_netgame_flag(void) { return 0; }
int32_t game_allegiance_get_teams(void);
int32_t game_allegiance_get_teams(void) { return 0; }
int32_t game_allegiance_set_teams(void);
int32_t game_allegiance_set_teams(void) { return 0; }
int32_t game_engine_bomb_silent_death(void);
int32_t game_engine_bomb_silent_death(void) { return 0; }
int32_t game_engine_client_respawned(void);
int32_t game_engine_client_respawned(void) { return 0; }
int32_t game_engine_network_player_score(void);
int32_t game_engine_network_player_score(void) { return 0; }
int32_t game_engine_objective_weapon_deleted(void);
int32_t game_engine_objective_weapon_deleted(void) { return 0; }
int32_t game_engine_read_network_state(void);
int32_t game_engine_read_network_state(void) { return 0; }
int32_t game_engine_traits_active(void);
int32_t game_engine_traits_active(void) { return 0; }
int32_t game_mode_no_aim_assist(void);
int32_t game_mode_no_aim_assist(void) { return 0; }
int32_t game_engine_write_network_state(void);
int32_t game_engine_write_network_state(void) { return 0; }
int32_t game_players_are_double_speed(void);
int32_t game_players_are_double_speed(void) { return 0; }
int32_t game_state_port_restamp_revert_time(void);
int32_t game_state_port_restamp_revert_time(void) { return 0; }
int32_t game_time_set_distributed(void);
int32_t game_time_set_distributed(void) { return 0; }
int32_t global_structure_bsp_index_get(void);
int32_t global_structure_bsp_index_get(void) { return 0; }
int32_t halo_asin(void);
int32_t halo_asin(void) { return 0; }
int32_t halo_atan2(void);
int32_t halo_atan2(void) { return 0; }
int32_t halo_cos(void);
int32_t halo_cos(void) { return 0; }
int32_t halo_sin(void);
int32_t halo_sin(void) { return 0; }
int32_t halo_tan(void);
int32_t halo_tan(void) { return 0; }
int32_t host_evidence_note(void);
int32_t host_evidence_note(void) { return 0; }
int32_t host_evidence_reset(void);
int32_t host_evidence_reset(void) { return 0; }
int32_t host_evidence_reset_machine(void);
int32_t host_evidence_reset_machine(void) { return 0; }
int32_t hs_effect_new(void);
int32_t hs_effect_new(void) { return 0; }
int32_t hs_effect_new_from_object_marker(void);
int32_t hs_effect_new_from_object_marker(void) { return 0; }
int32_t hs_runtime_port_shift_sleep_times(void);
int32_t hs_runtime_port_shift_sleep_times(void) { return 0; }
int32_t hud_activate_team_nav_point_with_flag(void);
int32_t hud_activate_team_nav_point_with_flag(void) { return 0; }
int32_t hud_activate_team_nav_point_with_object(void);
int32_t hud_activate_team_nav_point_with_object(void) { return 0; }
int32_t hud_autosave(void);
int32_t hud_autosave(void) { return 0; }
int32_t hud_deactivate_team_nav_point_with_flag(void);
int32_t hud_deactivate_team_nav_point_with_flag(void) { return 0; }
int32_t hud_deactivate_team_nav_point_with_object(void);
int32_t hud_deactivate_team_nav_point_with_object(void) { return 0; }
int32_t hud_messaging_port_message_count(void);
int32_t hud_messaging_port_message_count(void) { return 0; }
int32_t hud_messaging_port_timer_get(void);
int32_t hud_messaging_port_timer_get(void) { return 0; }
int32_t hud_messaging_port_timer_set(void);
int32_t hud_messaging_port_timer_set(void) { return 0; }
int32_t hud_unit_activate_nav_point_with_flag(void);
int32_t hud_unit_activate_nav_point_with_flag(void) { return 0; }
int32_t hud_unit_activate_nav_point_with_object(void);
int32_t hud_unit_activate_nav_point_with_object(void) { return 0; }
int32_t hud_unit_deactivate_nav_point_with_flag(void);
int32_t hud_unit_deactivate_nav_point_with_flag(void) { return 0; }
int32_t hud_unit_deactivate_nav_point_with_object(void);
int32_t hud_unit_deactivate_nav_point_with_object(void) { return 0; }
int32_t hud_unit_port_script_flags(void);
int32_t hud_unit_port_script_flags(void) { return 0; }
int32_t hud_unit_port_set_script_flags(void);
int32_t hud_unit_port_set_script_flags(void) { return 0; }
int32_t hud_weapon_port_script_flags(void);
int32_t hud_weapon_port_script_flags(void) { return 0; }
int32_t hud_weapon_port_set_script_flags(void);
int32_t hud_weapon_port_set_script_flags(void) { return 0; }
int32_t line_of_sight_explosion(void);
int32_t line_of_sight_explosion(void) { return 0; }
int32_t line_of_sight_rewind_window(void);
int32_t line_of_sight_rewind_window(void) { return 0; }
int32_t line_of_sight_flight_ticks(void);
int32_t line_of_sight_flight_ticks(void) { return 0; }
int32_t line_of_sight_flight_lands(void);
int32_t line_of_sight_flight_lands(void) { return 0; }
int32_t line_of_sight_log_allowed(void);
int32_t line_of_sight_log_allowed(void) { return 0; }
int32_t line_of_sight_shot(void);
int32_t line_of_sight_shot(void) { return 0; }
int32_t line_of_sight_summary_due(void);
int32_t line_of_sight_summary_due(void) { return 0; }
int32_t line_of_sight_verdict(void);
int32_t line_of_sight_verdict(void) { return 0; }
int32_t main_get_window_count(void);
int32_t main_get_window_count(void) { return 0; }
int32_t main_menu_is_active(void);
int32_t main_menu_is_active(void) { return 0; }
int32_t main_saving_map(void);
int32_t main_saving_map(void) { return 0; }
int32_t main_skip_cinematic(void);
int32_t main_skip_cinematic(void) { return 0; }
int32_t main_switch_structure_bsp(void);
int32_t main_switch_structure_bsp(void) { return 0; }
int32_t matrix4x3_rotation_from_axis_and_angle(void);
int32_t matrix4x3_rotation_from_axis_and_angle(void) { return 0; }
int32_t mcc_cache_tags_loaded(void);
int32_t mcc_cache_tags_loaded(void) { return 0; }
int32_t mcc_game_speed_clock(void);
int32_t mcc_game_speed_clock(void) { return 0; }
int32_t mcc_game_speed_receive(void);
int32_t mcc_game_speed_receive(void) { return 0; }
int32_t mcc_grenades_active(void);
int32_t mcc_grenades_active(void) { return 0; }
int32_t mcc_grenades_type_count(void);
int32_t mcc_grenades_type_count(void) { return 0; }
int32_t mcc_network_campaign_entry_size(void);
int32_t mcc_network_campaign_entry_size(void) { return 0; }
int32_t mcc_network_client_tick(void);
int32_t mcc_network_client_tick(void) { return 0; }
int32_t mcc_network_handle_campaign(void);
int32_t mcc_network_handle_campaign(void) { return 0; }
int32_t mcc_network_handle_inventories(void);
int32_t mcc_network_handle_inventories(void) { return 0; }
int32_t mcc_network_host_tick(void);
int32_t mcc_network_host_tick(void) { return 0; }
int32_t mcc_network_inventory_entry_size(void);
int32_t mcc_network_inventory_entry_size(void) { return 0; }
int32_t mcc_network_new_game(void);
int32_t mcc_network_new_game(void) { return 0; }
int32_t mcc_object_names_active(void);
int32_t mcc_object_names_active(void) { return 0; }
int32_t mcc_object_names_entry_size(void);
int32_t mcc_object_names_entry_size(void) { return 0; }
int32_t mcc_object_names_receive(void);
int32_t mcc_object_names_receive(void) { return 0; }
int32_t mcc_script_effects_host_movement(void);
int32_t mcc_script_effects_host_movement(void) { return 0; }
int32_t mcc_script_effects_preserve_body(void);
int32_t mcc_script_effects_preserve_body(void) { return 0; }
int32_t model_find_marker(void);
int32_t model_find_marker(void) { return 0; }
int32_t net_monitor_correction(void);
int32_t net_monitor_correction(void) { return 0; }
int32_t net_monitor_layout_bytes(void);
int32_t net_monitor_layout_bytes(void) { return 0; }
int32_t net_monitor_message_in(void);
int32_t net_monitor_message_in(void) { return 0; }
int32_t net_monitor_message_out(void);
int32_t net_monitor_message_out(void) { return 0; }
int32_t net_monitor_notice(void);
int32_t net_monitor_notice(void) { return 0; }
int32_t net_monitor_unit_state(void);
int32_t net_monitor_unit_state(void) { return 0; }
int32_t net_monitor_warning(void);
int32_t net_monitor_warning(void) { return 0; }
int32_t network_distributed_client_send(void);
int32_t network_distributed_client_send(void) { return 0; }
int32_t network_distributed_client_send_reliably(void);
int32_t network_distributed_client_send_reliably(void) { return 0; }
int32_t network_distributed_server_machines(void);
int32_t network_distributed_server_machines(void) { return 0; }
int32_t network_distributed_server_send_to_all_reliably(void);
int32_t network_distributed_server_send_to_all_reliably(void) { return 0; }
int32_t network_distributed_server_send_to_machine(void);
int32_t network_distributed_server_send_to_machine(void) { return 0; }
int32_t network_distributed_server_send_to_machine_reliably(void);
int32_t network_distributed_server_send_to_machine_reliably(void) { return 0; }
int32_t network_game_client_host_network_version(void);
int32_t network_game_client_host_network_version(void) { return 0; }
int network_game_client_host_fork_get(void);
int network_game_client_host_fork_get(void) { return -1; }
int32_t network_game_server_kick_machine(void);
int32_t network_game_server_kick_machine(void) { return 0; }
int32_t network_game_server_machine_address(void);
int32_t network_game_server_machine_address(void) { return 0; }
int32_t network_game_server_machine_reports_static_damage(void);
int32_t network_game_server_machine_reports_static_damage(void) { return 0; }
int32_t network_game_server_port_machine_is_virtual(void);
int32_t network_game_server_port_machine_is_virtual(void) { return 0; }
int32_t network_player_attach_unit(void);
int32_t network_player_attach_unit(void) { return 0; }
int32_t network_player_detach_unit(void);
int32_t network_player_detach_unit(void) { return 0; }
int32_t network_player_show_pickup(void);
int32_t network_player_show_pickup(void) { return 0; }
int32_t object_cause_damage(void);
int32_t object_cause_damage(void) { return 0; }
int32_t object_claim_scenario_name(void);
int32_t object_claim_scenario_name(void) { return 0; }
int32_t object_damage_update(void);
int32_t object_damage_update(void) { return 0; }
int32_t object_deactivate(void);
int32_t object_deactivate(void) { return 0; }
int32_t object_delete(void);
int32_t object_delete(void) { return 0; }
int32_t object_delete_immediately(void);
int32_t object_delete_immediately(void) { return 0; }
int32_t object_disconnect_from_map(void);
int32_t object_disconnect_from_map(void) { return 0; }
int32_t object_get_marker_by_name(void);
int32_t object_get_marker_by_name(void) { return 0; }
int32_t object_get_velocities(void);
int32_t object_get_velocities(void) { return 0; }
int32_t object_has_node(void);
int32_t object_has_node(void) { return 0; }
int32_t object_impulse_sound_new(void);
int32_t object_impulse_sound_new(void) { return 0; }
int32_t object_index_from_name_index(void);
int32_t object_index_from_name_index(void) { return 0; }
int32_t object_initialize_vitality(void);
int32_t object_initialize_vitality(void) { return 0; }
int32_t object_iterator_new(void);
int32_t object_iterator_new(void) { return 0; }
int32_t object_new(void);
int32_t object_new(void) { return 0; }
int32_t object_new_by_name(void);
int32_t object_new_by_name(void) { return 0; }
int32_t object_placement_data_new(void);
int32_t object_placement_data_new(void) { return 0; }
int32_t object_reconnect_to_map(void);
int32_t object_reconnect_to_map(void) { return 0; }
int32_t object_set_garbage(void);
int32_t object_set_garbage(void) { return 0; }
int32_t object_set_position(void);
int32_t object_set_position(void) { return 0; }
int32_t object_compute_node_matrices_recursive(void);
int32_t object_compute_node_matrices_recursive(void) { return 0; }
int32_t object_set_visibility(void);
int32_t object_set_visibility(void) { return 0; }
int32_t objects_get_activating_cluster_index(void);
int32_t objects_get_activating_cluster_index(void) { return 0; }
int32_t objects_port_set_activating_cluster(void);
int32_t objects_port_set_activating_cluster(void) { return 0; }
int32_t objects_scripting_attach(void);
int32_t objects_scripting_attach(void) { return 0; }
int32_t objects_scripting_detach(void);
int32_t objects_scripting_detach(void) { return 0; }
int32_t objects_scripting_set_scale(void);
int32_t objects_scripting_set_scale(void) { return 0; }
int32_t observer_up_from_forward(void);
int32_t observer_up_from_forward(void) { return 0; }
int32_t p2p_discord_identity(void);
int32_t p2p_discord_identity(void) { return 0; }
int32_t p2p_discord_sanitize(void);
int32_t p2p_discord_sanitize(void) { return 0; }
int32_t p2p_hardware_id_sanitize(void);
int32_t p2p_hardware_id_sanitize(void) { return 0; }
int32_t p2p_peer_endpoint_address(void);
int32_t p2p_peer_endpoint_address(void) { return 0; }
int32_t player_control_action_test_note(void);
int32_t player_control_action_test_note(void) { return 0; }
int32_t player_control_set_desired_weapon(void);
int32_t player_control_set_desired_weapon(void) { return 0; }
int32_t player_effect_port_screen_fade_get(void);
int32_t player_effect_port_screen_fade_get(void) { return 0; }
int32_t player_effect_port_screen_fade_set(void);
int32_t player_effect_port_screen_fade_set(void) { return 0; }
int32_t player_effect_port_scripted_active(void);
int32_t player_effect_port_scripted_active(void) { return 0; }
int32_t player_effect_port_scripted_end(void);
int32_t player_effect_port_scripted_end(void) { return 0; }
int32_t player_input_enable(void);
int32_t player_input_enable(void) { return 0; }
int32_t player_input_enabled(void);
int32_t player_input_enabled(void) { return 0; }
int32_t player_name_character_ascii(void);
int32_t player_name_character_ascii(void) { return 0; }
int32_t players_show_telefragged(void);
int32_t players_show_telefragged(void) { return 0; }
int32_t points_interpolate(void);
int32_t points_interpolate(void) { return 0; }
int32_t rasterizer_screen_effect_port_get(void);
int32_t rasterizer_screen_effect_port_get(void) { return 0; }
int32_t rasterizer_screen_effect_port_set(void);
int32_t rasterizer_screen_effect_port_set(void) { return 0; }
int32_t render_interpolation_correct_object(void);
int32_t render_interpolation_correct_object(void) { return 0; }
int32_t scenario_leaf_index_from_point(void);
int32_t scenario_leaf_index_from_point(void) { return 0; }
int32_t scenario_location_from_point(void);
int32_t scenario_location_from_point(void) { return 0; }
int32_t scenery_animation_start_at_frame(void);
int32_t scenery_animation_start_at_frame(void) { return 0; }
int32_t scripted_camera_object_relative_to(void);
int32_t scripted_camera_object_relative_to(void) { return 0; }
int32_t scripted_camera_set_camera_point_relative(void);
int32_t scripted_camera_set_camera_point_relative(void) { return 0; }
int32_t scripted_hud_messages_clear(void);
int32_t scripted_hud_messages_clear(void) { return 0; }
int32_t scripted_hud_set_flashing_state(void);
int32_t scripted_hud_set_flashing_state(void) { return 0; }
int32_t scripted_hud_set_objective(void);
int32_t scripted_hud_set_objective(void) { return 0; }
int32_t scripted_hud_set_state_message(void);
int32_t scripted_hud_set_state_message(void) { return 0; }
int32_t scripted_looping_sound_start(void);
int32_t scripted_looping_sound_start(void) { return 0; }
int32_t scripted_looping_sound_stop(void);
int32_t scripted_looping_sound_stop(void) { return 0; }
int32_t scripted_player_effect_set_rotation(void);
int32_t scripted_player_effect_set_rotation(void) { return 0; }
int32_t scripted_player_effect_set_translation(void);
int32_t scripted_player_effect_set_translation(void) { return 0; }
int32_t scripted_player_effect_start(void);
int32_t scripted_player_effect_start(void) { return 0; }
int32_t scripted_player_effect_stop(void);
int32_t scripted_player_effect_stop(void) { return 0; }
int32_t scripted_sound_new(void);
int32_t scripted_sound_new(void) { return 0; }
int32_t sound_stop_impulse(void);
int32_t sound_stop_impulse(void) { return 0; }
int32_t system_free(void);
int32_t system_free(void) { return 0; }
int32_t tag_index_is_group(void);
int32_t tag_index_is_group(void) { return 0; }
int32_t tag_iterator_new(void);
int32_t tag_iterator_new(void) { return 0; }
int32_t tag_iterator_next(void);
int32_t tag_iterator_next(void) { return 0; }
int32_t unit_can_enter_seat(void);
int32_t unit_can_enter_seat(void) { return 0; }
int32_t unit_close(void);
int32_t unit_close(void) { return 0; }
int32_t unit_control(void);
int32_t unit_control(void) { return 0; }
int32_t unit_enter_seat(void);
int32_t unit_enter_seat(void) { return 0; }
int32_t unit_exit_seat_end(void);
int32_t unit_exit_seat_end(void) { return 0; }
int32_t unit_get_camera_position(void);
int32_t unit_get_camera_position(void) { return 0; }
int32_t unit_get_head_position(void);
int32_t unit_get_head_position(void) { return 0; }
int32_t unit_has_animation_to_enter_seat(void);
int32_t unit_has_animation_to_enter_seat(void) { return 0; }
int32_t unit_inventory_get_weapon(void);
int32_t unit_inventory_get_weapon(void) { return 0; }
int32_t unit_kill(void);
int32_t unit_kill(void) { return 0; }
int32_t unit_kill_no_statistics(void);
int32_t unit_kill_no_statistics(void) { return 0; }
int32_t unit_kill_silent(void);
int32_t unit_kill_silent(void) { return 0; }
int32_t unit_leap_begin(void);
int32_t unit_leap_begin(void) { return 0; }
int32_t unit_melee_attack_begin(void);
int32_t unit_melee_attack_begin(void) { return 0; }
int32_t unit_network_add_weapon(void);
int32_t unit_network_add_weapon(void) { return 0; }
int32_t unit_network_drop_weapon(void);
int32_t unit_network_drop_weapon(void) { return 0; }
int32_t unit_network_forget_weapon(void);
int32_t unit_network_forget_weapon(void) { return 0; }
int32_t unit_open(void);
int32_t unit_open(void) { return 0; }
int32_t unit_port_correct_damage_animation(void);
int32_t unit_port_correct_damage_animation(void) { return 0; }
int32_t unit_port_play_user_animation(void);
int32_t unit_port_play_user_animation(void) { return 0; }
int32_t unit_port_resurrect(void);
int32_t unit_port_resurrect(void) { return 0; }
int32_t unit_scripting_set_current_vitality_of(void);
int32_t unit_scripting_set_current_vitality_of(void) { return 0; }
int32_t unit_set_actively_controlled(void);
int32_t unit_set_actively_controlled(void) { return 0; }
int32_t unit_start_animation_impulse(void);
int32_t unit_start_animation_impulse(void) { return 0; }
int32_t unit_stop_custom_animation(void);
int32_t unit_stop_custom_animation(void) { return 0; }
int32_t unit_unarmed_melee_damage(void);
int32_t unit_unarmed_melee_damage(void) { return 0; }
int32_t update_client_distributed_input(void);
int32_t update_client_distributed_input(void) { return 0; }
int32_t update_client_handle_relayed_action(void);
int32_t update_client_handle_relayed_action(void) { return 0; }
int32_t update_queues_distributed_reset(void);
int32_t update_queues_distributed_reset(void) { return 0; }
int32_t update_queues_reset_and_fill_with_lies(void);
int32_t update_queues_reset_and_fill_with_lies(void) { return 0; }
int32_t update_server_handle_distributed_input(void);
int32_t update_server_handle_distributed_input(void) { return 0; }
int32_t update_server_ticked_update_number(void);
int32_t update_server_ticked_update_number(void) { return 0; }
int32_t vectors_interpolate(void);
int32_t vectors_interpolate(void) { return 0; }
int32_t weapon_is_flag(void);
int32_t weapon_is_flag(void) { return 0; }
void *game_engine_get_variant(void);
void *game_engine_get_variant(void) { return distributed_stubs_zero; }
void *global_scenario_get(void);
void *global_scenario_get(void) { return distributed_stubs_zero; }
void *global_structure_bsp_get(void);
void *global_structure_bsp_get(void) { return distributed_stubs_zero; }
void *machine_get_player_list(void);
void *machine_get_player_list(void) { return distributed_stubs_zero; }
void *matrix4x3_transform_vector(void);
void *matrix4x3_transform_vector(void) { return distributed_stubs_zero; }
void *mcc_seat_parent(void);
void *mcc_seat_parent(void) { return 0; }
void *opensauce_units_seat_parent(void);
void *opensauce_units_seat_parent(void) { return 0; }
void *network_game_get_game(void);
void *network_game_get_game(void) { return distributed_stubs_zero; }
void *network_game_server_machine_hardware_id(void);
void *network_game_server_machine_hardware_id(void) { return distributed_stubs_zero; }
void *object_iterator_next(void);
void *object_iterator_next(void) { return 0; }
void *observer_get_camera(void);
void *observer_get_camera(void) { return distributed_stubs_zero; }
void *scenario_get_game_globals(void);
void *scenario_get_game_globals(void) { return distributed_stubs_zero; }
void *structure_bsp_get_cluster_pvs(void);
void *structure_bsp_get_cluster_pvs(void) { return distributed_stubs_zero; }

void *tag_block_get_element_with_size(void);
void *tag_block_get_element_with_size(void) { return distributed_stubs_zero; }
void *tag_get(void);
void *tag_get(void) { return distributed_stubs_zero; }
void *tag_get_name(void);
void *tag_get_name(void) { return distributed_stubs_zero; }
void *update_server_update_actions(void);
void *update_server_update_actions(void) { return distributed_stubs_zero; }
float game_engine_traits_gravity_multiplier(void);
float game_engine_traits_gravity_multiplier(void) { return 0.0f; }
float game_engine_traits_jump_multiplier(void);
float game_engine_traits_jump_multiplier(void) { return 0.0f; }
float object_get_maximum_body_vitality(void);
float object_get_maximum_body_vitality(void) { return 0.0f; }
int32_t halo_linux_fopen(void);
int32_t halo_linux_fopen(void) { return 0; }
int32_t halo_linux_fprintf(void);
int32_t halo_linux_fprintf(void) { return 0; }
int32_t global_network_game_client_get(void);
int32_t global_network_game_client_get(void) { return 0; }
int32_t global_network_game_server_get(void);
int32_t global_network_game_server_get(void) { return 0; }
int32_t mcc_share_answer_result(void);
int32_t mcc_share_answer_result(void) { return 0; }
int32_t mcc_share_decline(void);
int32_t mcc_share_decline(void) { return 0; }
int32_t mcc_admission_holding(void);
int32_t mcc_admission_holding(void) { return 0; }
int32_t mcc_admission_take(void);
int32_t mcc_admission_take(void) { return 0; }
int32_t mcc_identity_host_admission(void);
int32_t mcc_identity_host_admission(void) { return 0; }
int32_t network_game_server_map_share_machine(void);
int32_t network_game_server_map_share_machine(void) { return 0; }
/* (network_damage.c asks whether Stubbs mode is on: stubbs_mode.c) */
unsigned char stubbs_mode_active(void);
unsigned char stubbs_mode_active(void) { return 0; }
/* (bans' addresses, kept as a keyed hash: no key here) */
int32_t platform_translate_path(void);
int32_t platform_translate_path(void) { return 0; }
int32_t posix_browser_ban_key(void);
int32_t posix_browser_ban_key(void) { return 0; }
int32_t content_sha256_begin(void);
int32_t content_sha256_begin(void) { return 0; }
int32_t content_sha256_add(void);
int32_t content_sha256_add(void) { return 0; }
int32_t content_sha256_end(void);
int32_t content_sha256_end(void) { return 0; }
