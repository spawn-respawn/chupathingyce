/* server_stubs.c: what server_messages_fuzz.c does not need of the rest of
the game, each doing nothing and answering 0 (no Direct3D, no game loaded, no
transport, Delta or MCC). Made from the link's missing symbols; one the
handlers need an answer from is in the harness. */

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
int32_t XFindClose(void);
int32_t XFindClose(void) { return 0; }
int32_t XFindFirstNicknameW(void);
int32_t XFindFirstNicknameW(void) { return 0; }
int32_t XSetNicknameW(void);
int32_t XSetNicknameW(void) { return 0; }
int32_t browser_host_gametype(void);
int32_t browser_host_gametype(void) { return 0; }
int32_t browser_host_update(void);
int32_t browser_host_update(void) { return 0; }
int32_t browser_host_workshop(void);
int32_t browser_host_workshop(void) { return 0; }
int32_t byte_swap_message_header(void);
int32_t byte_swap_message_header(void) { return 0; }
int32_t cache_files_map_choose(void);
int32_t cache_files_map_choose(void) { return 0; }
int32_t cache_files_map_installed(void);
int32_t cache_files_map_installed(void) { return 0; }
int32_t cache_files_map_needs_delta(void);
int32_t cache_files_map_needs_delta(void) { return 0; }
int32_t cache_files_precache_map_loaded(void);
int32_t cache_files_precache_map_loaded(void) { return 0; }
int32_t config_changes(void);
int32_t config_changes(void) { return 0; }
int32_t config_integer(void);
int32_t config_integer(void) { return 0; }
int32_t config_string(void);
int32_t config_string(void) { return 0; }
int32_t data_iterator_new(void);
int32_t data_iterator_new(void) { return 0; }
int32_t data_iterator_next(void);
int32_t data_iterator_next(void) { return 0; }
int32_t dedicated_playlist_count(void);
int32_t dedicated_playlist_count(void) { return 0; }
int32_t dedicated_playlist_map(void);
int32_t dedicated_playlist_map(void) { return 0; }
int32_t dedicated_server_active(void);
int32_t dedicated_server_active(void) { return 0; }
int32_t delta_compat_join_marked(void);
int32_t delta_compat_join_marked(void) { return 0; }
int32_t delta_legacy_hold(void);
int32_t delta_legacy_hold(void) { return 0; }
int32_t delta_legacy_host_game_at(void);
int32_t delta_legacy_host_game_at(void) { return 0; }
int32_t delta_peer_advertised_flags(void);
int32_t delta_peer_advertised_flags(void) { return 0; }
int32_t delta_peer_advertised_old_layout(void);
int32_t delta_peer_advertised_old_layout(void) { return 0; }
int32_t delta_peer_advertised_wire(void);
int32_t delta_peer_advertised_wire(void) { return 0; }
int32_t delta_peer_game_host_frame(void);
int32_t delta_peer_game_host_frame(void) { return 0; }
int32_t delta_peer_game_machine_lacks(void);
int32_t delta_peer_game_machine_lacks(void) { return 0; }
int32_t delta_peer_game_machine_memory_class(void);
int32_t delta_peer_game_machine_memory_class(void) { return 0; }
int32_t delta_peer_game_machine_legacy_version(void);
int32_t delta_peer_game_machine_legacy_version(void) { return 0; }
int32_t delta_peer_game_machine_pending(void);
int32_t delta_peer_game_machine_pending(void) { return 0; }
int32_t delta_peer_game_machine_platform(void);
int32_t delta_peer_game_machine_platform(void) { return 0; }
int32_t delta_peer_game_machine_under_floor(void);
int32_t delta_peer_game_machine_under_floor(void) { return 0; }
int32_t delta_peer_game_stop(void);
int32_t delta_peer_game_stop(void) { return 0; }
int32_t delta_peer_hosting_delta(void);
int32_t delta_peer_hosting_delta(void) { return 0; }
int32_t display_error_text_when_main_menu_loaded(void);
int32_t display_error_text_when_main_menu_loaded(void) { return 0; }
int32_t display_error_when_main_menu_loaded(void);
int32_t display_error_when_main_menu_loaded(void) { return 0; }
int32_t distributed_send_notice_to_machine(void);
int32_t distributed_send_notice_to_machine(void) { return 0; }
int32_t game_connection(void);
int32_t game_connection(void) { return 0; }
int32_t game_connection_set(void);
int32_t game_connection_set(void) { return 0; }
int32_t game_dispose_from_old_map(void);
int32_t game_dispose_from_old_map(void) { return 0; }
int32_t game_engine_bomb_host_traits(void);
int32_t game_engine_bomb_host_traits(void) { return 0; }
int32_t game_engine_get_current_stage(void);
int32_t game_engine_get_current_stage(void) { return 0; }
int32_t game_engine_override_map_name(void);
int32_t game_engine_override_map_name(void) { return 0; }
int32_t game_engine_running(void);
int32_t game_engine_running(void) { return 0; }
int32_t game_engine_update(void);
int32_t game_engine_update(void) { return 0; }
int32_t game_in_progress(void);
int32_t game_in_progress(void) { return 0; }
int32_t game_initialize_for_new_map(void);
int32_t game_initialize_for_new_map(void) { return 0; }
int32_t game_load(void);
int32_t game_load(void) { return 0; }
int32_t game_map_loaded(void);
int32_t game_map_loaded(void) { return 0; }
int32_t game_options_new(void);
int32_t game_options_new(void) { return 0; }
int32_t game_precache_new_map(void);
int32_t game_precache_new_map(void) { return 0; }
int32_t game_set_game_variant(void);
int32_t game_set_game_variant(void) { return 0; }
int32_t game_set_game_variant_options(void);
int32_t game_set_game_variant_options(void) { return 0; }
int32_t game_set_game_mode_options(void);
int32_t game_set_game_mode_options(void) { return 0; }
int32_t delta_peer_game_machine_modes(void);
int32_t delta_peer_game_machine_modes(void) { return 0; }
int delta_peer_game_machine_local_players(int machine_index);
int delta_peer_game_machine_local_players(int machine_index) { (void)machine_index; return 0; }
/* (determinism_check.c) no check's game in the harness */
int determinism_check_active(void);
int determinism_check_active(void) { return 0; }
static unsigned char stub_mode_options[16];
unsigned char const *player_ui_get_game_mode_options(void);
unsigned char const *player_ui_get_game_mode_options(void) { return stub_mode_options; }
unsigned char const *network_game_client_mode_options(void);
unsigned char const *network_game_client_mode_options(void) { return stub_mode_options; }
int32_t opensauce_maps_host_needs_delta(void);
int32_t opensauce_maps_host_needs_delta(void) { return 0; }
int32_t opensauce_maps_join_refusal(void);
int32_t opensauce_maps_join_refusal(void) { return 0; }
int32_t p2p_set_game_kind(void);
int32_t p2p_set_game_kind(void) { return 0; }
int32_t p2p_set_game_population(void);
int32_t p2p_set_game_population(void) { return 0; }
int32_t mpbots_machine_is_bot(void);
int32_t mpbots_machine_is_bot(void) { return 0; }
int32_t game_time_end(void);
int32_t game_time_end(void) { return 0; }
int32_t game_unload(void);
int32_t game_unload(void) { return 0; }
int32_t game_variant_options_default(void);
int32_t game_variant_options_default(void) { return 0; }
int32_t global_network_game_client_get(void);
int32_t global_network_game_client_get(void) { return 0; }
int32_t host_rules_joins_locked(void);
int32_t host_rules_joins_locked(void) { return 0; }
int32_t invite_prompt_ask(void);
int32_t invite_prompt_ask(void) { return 0; }
int32_t invite_prompt_ask_cancel(void);
int32_t invite_prompt_ask_cancel(void) { return 0; }
int32_t late_join_player_added(void);
int32_t late_join_player_added(void) { return 0; }
/* (network co-op's campaign progress: port/linux/game/coop_progress.c) */
int32_t coop_progress_client_level_started(void);
int32_t coop_progress_client_level_started(void) { return 0; }
int32_t main_get_difficulty(void);
int32_t main_get_difficulty(void) { return 0; }
int32_t main_load_ui_scenario(void);
int32_t main_load_ui_scenario(void) { return 0; }
int32_t main_menu_unload(void);
int32_t main_menu_unload(void) { return 0; }
int32_t main_set_difficulty(void);
int32_t main_set_difficulty(void) { return 0; }
int32_t main_set_multiplayer_map_name(void);
int32_t main_set_multiplayer_map_name(void) { return 0; }
int32_t map_family_parse(void);
int32_t map_family_parse(void) { return 0; }
int32_t map_share_fetch_machine_name(void);
int32_t map_share_fetch_machine_name(void) { return 0; }
int32_t map_share_host_downloading(void);
int32_t map_share_host_downloading(void) { return 0; }
int32_t mcc_cache_tags_loaded(void);
int32_t mcc_cache_tags_loaded(void) { return 0; }
int32_t mcc_identity_host_clear(void);
int32_t mcc_identity_host_clear(void) { return 0; }
int32_t mcc_identity_host_overlay(void);
int32_t mcc_identity_host_overlay(void) { return 0; }
int32_t mcc_identity_host_ready(void);
int32_t mcc_identity_host_ready(void) { return 0; }
int32_t mcc_identity_prepare_host(void);
int32_t mcc_identity_prepare_host(void) { return 0; }
int32_t mcc_level_name(void);
int32_t mcc_level_name(void) { return 0; }
int32_t mcc_maps_find(void);
int32_t mcc_maps_find(void) { return -1; }
int32_t mcc_maps_name(void);
int32_t mcc_maps_name(void) { return 0; }
uint32_t mcc_maps_rescan_count(void);
uint32_t mcc_maps_rescan_count(void) { return 0; }
int32_t mcc_main_network_load_failed(void);
int32_t mcc_main_network_load_failed(void) { return 0; }
int32_t mcc_ui_team_request(void);
int32_t mcc_ui_team_request(void) { return 0; }
int32_t mcc_validation_cancel(void);
int32_t mcc_validation_cancel(void) { return 0; }
int32_t mcc_validation_error(void);
int32_t mcc_validation_error(void) { return 0; }
int32_t mcc_validation_lookup(void);
int32_t mcc_validation_lookup(void) { return 0; }
int32_t mcc_validation_request(void);
int32_t mcc_validation_request(void) { return 0; }
int32_t mcc_validation_update(void);
int32_t mcc_validation_update(void) { return 0; }
int32_t mcc_workshop_listing(void);
int32_t mcc_workshop_listing(void) { return 0; }
int32_t mcc_workshop_map_title(void);
int32_t mcc_workshop_map_title(void) { return 0; }
int32_t network_connection_connected(void);
int32_t network_connection_connected(void) { return 0; }
int32_t network_connection_delete(void);
int32_t network_connection_delete(void) { return 0; }
int32_t network_connection_get_datagram_port(void);
int32_t network_connection_get_datagram_port(void) { return 0; }
int32_t network_connection_idle(void);
int32_t network_connection_idle(void) { return 0; }
int32_t network_connection_new(void);
int32_t network_connection_new(void) { return 0; }
int32_t network_connection_read(void);
int32_t network_connection_read(void) { return 0; }
int32_t network_connection_server_accept_client_connection(void);
int32_t network_connection_server_accept_client_connection(void) { return 0; }
int32_t network_connection_set_connection_rejection_procedure(void);
int32_t network_connection_set_connection_rejection_procedure(void) { return 0; }
int32_t network_damage_host_tables_allocate(void);
int32_t network_damage_host_tables_allocate(void) { return 0; }
int32_t network_damage_host_tables_free(void);
int32_t network_damage_host_tables_free(void) { return 0; }
int32_t network_game_port_hosting_local(void);
int32_t network_game_port_hosting_local(void) { return 0; }
int32_t network_distributed_address_full(void);
int32_t network_distributed_address_full(void) { return 0; }
int32_t network_distributed_address_limit(void);
int32_t network_distributed_address_limit(void) { return 0; }
int32_t network_distributed_ban(void);
int32_t network_distributed_ban(void) { return 0; }
int32_t network_distributed_ban_until(void);
int32_t network_distributed_ban_until(void) { return 0; }
int32_t network_distributed_banned(void);
int32_t network_distributed_banned(void) { return 0; }
int32_t network_distributed_host_notice(void);
int32_t network_distributed_host_notice(void) { return 0; }
int32_t network_distributed_kick(void);
int32_t network_distributed_kick(void) { return 0; }
int32_t network_distributed_kick_reason(void);
int32_t network_distributed_kick_reason(void) { return 0; }
int32_t network_distributed_lobby_budget_reset(void);
int32_t network_distributed_lobby_budget_reset(void) { return 0; }
int32_t network_distributed_machine_gone(void);
int32_t network_distributed_machine_gone(void) { return 0; }
int32_t network_game_client_get_connection(void);
int32_t network_game_client_get_connection(void) { return 0; }
int32_t network_game_client_get_game(void);
int32_t network_game_client_get_game(void) { return 0; }
int32_t network_game_client_get_local_machine_index(void);
int32_t network_game_client_get_local_machine_index(void) { return 0; }
int32_t network_game_client_get_machine_index(void);
int32_t network_game_client_get_machine_index(void) { return 0; }
int32_t network_game_get_random_seed(void);
int32_t network_game_get_random_seed(void) { return 0; }
int32_t network_game_is_splitscreen_local(void);
int32_t network_game_is_splitscreen_local(void) { return 0; }
int32_t network_game_player_is_local(void);
int32_t network_game_player_is_local(void) { return 0; }
int32_t network_game_solo_game(void);
int32_t network_game_solo_game(void) { return 0; }
int32_t network_server_allow_client_connections(void);
int32_t network_server_allow_client_connections(void) { return 0; }
int32_t network_server_close_client_connection(void);
int32_t network_server_close_client_connection(void) { return 0; }
int32_t object_iterator_new(void);
int32_t object_iterator_new(void) { return 0; }
int32_t object_iterator_next(void);
int32_t object_iterator_next(void) { return 0; }
int32_t p2p_hosting_has_password(void);
int32_t p2p_hosting_has_password(void) { return 0; }
int32_t p2p_set_game_listing(void);
int32_t p2p_set_game_listing(void) { return 0; }
int32_t p2p_set_game_player_counts(void);
int32_t p2p_set_game_player_counts(void) { return 0; }
int32_t party_teams_pregame(void);
int32_t party_teams_pregame(void) { return 0; }
int32_t player_delete(void);
int32_t player_delete(void) { return 0; }
int32_t player_new(void);
int32_t player_new(void) { return 0; }
int32_t player_profile_get_random_color(void);
int32_t player_profile_get_random_color(void) { return 0; }
int32_t player_profile_get_random_good_color(void);
int32_t player_profile_get_random_good_color(void) { return 0; }
int32_t player_ui_game_variant_specified(void);
int32_t player_ui_game_variant_specified(void) { return 0; }
int32_t player_ui_get_active_player_profile(void);
int32_t player_ui_get_active_player_profile(void) { return 0; }
int32_t player_ui_get_game_variant_options(void);
int32_t player_ui_get_game_variant_options(void) { return 0; }
int32_t player_ui_local_player_wants_to_play_multiplayer(void);
int32_t player_ui_local_player_wants_to_play_multiplayer(void) { return 0; }
int32_t profile_names_local_game_name(void);
int32_t profile_names_local_game_name(void) { return 0; }
int32_t server_matchmaking_pregame(void);
int32_t server_matchmaking_pregame(void) { return 0; }
int32_t team_change_late_joiner(void);
int32_t team_change_late_joiner(void) { return 0; }
int32_t transport_get_key(void);
int32_t transport_get_key(void) { return 0; }
int32_t transport_get_key_id(void);
int32_t transport_get_key_id(void) { return 0; }
int32_t transport_network_available(void);
int32_t transport_network_available(void) { return 0; }
int32_t transport_server_initialize(void);
int32_t transport_server_initialize(void) { return 0; }
int32_t transport_server_terminate(void);
int32_t transport_server_terminate(void) { return 0; }
int32_t update_server_handle_client_update(void);
int32_t update_server_handle_client_update(void) { return 0; }
int32_t update_server_next_update(void);
int32_t update_server_next_update(void) { return 0; }
int32_t write_endpoint(void);
int32_t write_endpoint(void) { return 0; }
int32_t delta_legacy_mcc_version(void);
int32_t delta_legacy_mcc_version(void) { return 0; }
int32_t delta_platform_floor(void);
int32_t delta_platform_floor(void) { return 0; }
int32_t network_distributed_mcc_share_message(void);
int32_t network_distributed_mcc_admission_holding(void);
int32_t network_distributed_mcc_admission_holding(void) { return 0; }
int32_t network_distributed_mcc_admission_message(void);
int32_t network_distributed_mcc_admission_message(void) { return 0; }
int32_t network_distributed_mcc_share_message(void) { return 0; }
int32_t stubbs_mode_active(void);
int32_t stubbs_mode_active(void) { return 0; }
unsigned char shadowrun_mode_active(void);
unsigned char shadowrun_mode_active(void) { return 0; }
int32_t game_engine_shadowrun_rounds_to_win(void);
int32_t game_engine_shadowrun_rounds_to_win(void) { return 0; }
int32_t game_engine_shadowrun_listed_rounds_to_win(void);
int32_t game_engine_shadowrun_listed_rounds_to_win(void) { return 0; }
int32_t stubbs_multiplayer_remote_machine_refused(void);
int32_t stubbs_multiplayer_remote_machine_refused(void) { return 0; }
int32_t cache_files_map_loadable(void);
int32_t cache_files_map_loadable(void) { return 0; }
int32_t game_precache_new_map_refusable(void);
int32_t game_precache_new_map_refusable(void) { return 0; }
int32_t errors_clear(void);
int32_t errors_clear(void) { return 0; }
int32_t network_game_abort(void);
int32_t network_game_abort(void) { return 0; }
int32_t main_goto_main_menu(void);
int32_t main_goto_main_menu(void) { return 0; }
/* (the host's late joiners' table: network_game_server_create takes it) */
#include <stdlib.h>
void *system_malloc(int32_t size);
void *system_malloc(int32_t size) { return malloc((size_t)size); }
void system_free(void *pointer);
void system_free(void *pointer) { free(pointer); }
/* the OpenCE compatibility wire's game side (opence_wire_game.c): a host
that hosts its rules, so the join word's reading with feature bits is
fuzzed too; none needed now, so every machine is admitted */
struct game_variant;
struct network_game_server;
int opence_wire_host_takes_features(void);
int opence_wire_host_takes_features(void) { return 1; }
int opence_wire_host_reads_features(void);
int opence_wire_host_reads_features(void) { return 1; }
int opence_wire_host_lobby_status(void);
int opence_wire_host_lobby_status(void) { return 1; }
/* (its roster previews: answered, as a host under way does, the request
read and checked by the wire's own tests) */
struct transport_address;
int opence_wire_host_answers_previews(void);
int opence_wire_host_answers_previews(void) { return 1; }
void opence_wire_preview_answer(struct network_game_server *server, struct transport_address const *source,
	void const *message, int size);
void opence_wire_preview_answer(struct network_game_server *server, struct transport_address const *source,
	void const *message, int size)
{
	(void)server;
	(void)source;
	(void)message;
	(void)size;
}
void opence_wire_lobby_host_frame(void);
void opence_wire_lobby_host_frame(void) { }
unsigned opence_wire_host_advertised_version(unsigned announce);
unsigned opence_wire_host_advertised_version(unsigned announce) { return announce; }
static int opence_wire_stub_word;
void opence_wire_host_join_features(int word);
void opence_wire_host_join_features(int word) { opence_wire_stub_word = word; }
int opence_wire_host_admission_refused(int32_t machine_index, int local);
int opence_wire_host_admission_refused(int32_t machine_index, int local) { (void)machine_index; (void)local; return 0; }
unsigned opence_wire_host_machine_features(int32_t machine_index);
unsigned opence_wire_host_machine_features(int32_t machine_index) { (void)machine_index; return 0; }
int opence_wire_host_round_rule(struct game_variant const *variant);
int opence_wire_host_round_rule(struct game_variant const *variant) { (void)variant; return 0; }
/* (Shadowrun's console link, shadowrun_network.c: no console host here) */
unsigned char shadowrun_network_console_host(void);
unsigned char shadowrun_network_console_host(void) { return 0; }
void shadowrun_network_console_link_host_frame(unsigned char const *machine_indices, uint32_t const *addresses, int count);
void shadowrun_network_console_link_host_frame(unsigned char const *machine_indices, uint32_t const *addresses, int count)
{
	(void)machine_indices;
	(void)addresses;
	(void)count;
}
