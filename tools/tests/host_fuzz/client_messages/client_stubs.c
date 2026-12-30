/* client_stubs.c: what client_messages_fuzz.c does not need of the rest of
the game, each doing nothing and answering 0 (no Direct3D, no map loaded, no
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
int32_t cache_files_give_time_to_precache(void);
int32_t cache_files_give_time_to_precache(void) { return 0; }
int32_t cache_files_show_multiplayer_unavailable(void);
int32_t cache_files_show_multiplayer_unavailable(void) { return 0; }
int32_t cancel_connect_process(void);
int32_t cancel_connect_process(void) { return 0; }
int32_t data_iterator_new(void);
int32_t data_iterator_new(void) { return 0; }
int32_t data_iterator_next(void);
int32_t data_iterator_next(void) { return 0; }
int32_t datum_get(void);
int32_t datum_get(void) { return 0; }
int32_t dedicated_server_active(void);
int32_t dedicated_server_active(void) { return 0; }
int32_t delta_compat_join_mark(void);
int32_t delta_compat_join_mark(void) { return 0; }
int32_t delta_compat_opence_server(void);
int32_t delta_compat_opence_server(void) { return 0; }
int32_t delta_compat_read_project(void);
int32_t delta_compat_read_project(void) { return 0; }
int32_t delta_compat_project_name(void);
int32_t delta_compat_project_name(void) { return 0; }
int32_t delta_legacy_maximum(void);
int32_t delta_legacy_maximum(void) { return 0; }
int32_t delta_legacy_minimum(void);
int32_t delta_legacy_minimum(void) { return 0; }
int32_t delta_peer_advertised_host_wire(void);
int32_t delta_peer_advertised_host_wire(void) { return 0; }
int32_t delta_peer_advertised_speaks_delta(void);
int32_t delta_peer_advertised_speaks_delta(void) { return 0; }
int32_t delta_peer_advertised_wire_matches(void);
int32_t delta_peer_advertised_wire_matches(void) { return 0; }
int32_t delta_peer_game_client_frame(void);
int32_t delta_peer_game_client_frame(void) { return 0; }
int32_t delta_peer_game_host_agreed_mcc_maps(void);
int32_t delta_peer_game_host_agreed_mcc_maps(void) { return 0; }
int32_t delta_peer_game_host_number(void);
int32_t delta_peer_game_host_number(void) { return 0; }
int32_t delta_peer_game_stop(void);
int32_t delta_peer_game_stop(void) { return 0; }
int32_t delta_peer_game_under_floor(void);
int32_t delta_peer_game_under_floor(void) { return 0; }
int32_t delta_peer_host_player_limit(void);
int32_t delta_peer_host_player_limit(void) { return 0; }
int32_t delta_wire_compare(void);
int32_t delta_wire_compare(void) { return 0; }
int32_t delta_wire_parse(void);
int32_t delta_wire_parse(void) { return 0; }
int32_t display_error(void);
int32_t display_error(void) { return 0; }
int32_t display_error_text_deferred(void);
int32_t display_error_text_deferred(void) { return 0; }
int32_t display_error_text_when_main_menu_loaded(void);
int32_t display_error_text_when_main_menu_loaded(void) { return 0; }
int32_t display_error_when_main_menu_loaded(void);
int32_t display_error_when_main_menu_loaded(void) { return 0; }
int32_t game_connection_set(void);
int32_t game_connection_set(void) { return 0; }
int32_t game_dispose_from_old_map(void);
int32_t game_dispose_from_old_map(void) { return 0; }
int32_t game_engine_player_added(void);
int32_t game_engine_player_added(void) { return 0; }
int32_t game_engine_running(void);
int32_t game_engine_running(void) { return 0; }
int32_t game_engine_switch_to_postgame(void);
int32_t game_engine_switch_to_postgame(void) { return 0; }
int32_t game_in_progress(void);
int32_t game_in_progress(void) { return 0; }
int32_t game_initial_pulse(void);
int32_t game_initial_pulse(void) { return 0; }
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
static unsigned char stub_mode_options[16];
unsigned char const *network_game_mode_options(void);
unsigned char const *network_game_mode_options(void) { return stub_mode_options; }
int32_t game_time_client_catch_up_ticks(void);
int32_t game_time_client_catch_up_ticks(void) { return 30; }
int32_t game_time_end(void);
int32_t game_time_end(void) { return 0; }
int32_t game_time_set_distributed(void);
int32_t game_time_set_distributed(void) { return 0; }
int32_t game_time_start(void);
int32_t game_time_start(void) { return 0; }
int32_t game_unload(void);
int32_t game_unload(void) { return 0; }
int32_t global_network_game_server_get(void);
int32_t global_network_game_server_get(void) { return 0; }
int32_t late_join_player_added(void);
int32_t late_join_player_added(void) { return 0; }
/* (network co-op's campaign progress: port/linux/game/coop_progress.c) */
int32_t coop_progress_client_level_started(void);
int32_t coop_progress_client_level_started(void) { return 0; }
int32_t coop_progress_client_round_ended(void);
int32_t coop_progress_client_round_ended(void) { return 0; }
int32_t coop_progress_client_lobby_map(void);
int32_t coop_progress_client_lobby_map(void) { return 0; }
int32_t local_player_get_next(void);
int32_t local_player_get_next(void) { return 0; }
int32_t local_player_set_player_index(void);
int32_t local_player_set_player_index(void) { return 0; }
int32_t machine_remove_player(void);
int32_t machine_remove_player(void) { return 0; }
int32_t main_load_ui_scenario(void);
int32_t main_load_ui_scenario(void) { return 0; }
int32_t main_menu_unload(void);
int32_t main_menu_unload(void) { return 0; }
int32_t main_set_multiplayer_map_name(void);
int32_t main_set_multiplayer_map_name(void) { return 0; }
int32_t map_share_client_message(void);
int32_t map_share_client_message(void) { return 0; }
int32_t map_share_fetch_game_record(void);
int32_t map_share_fetch_game_record(void) { return 0; }
int32_t map_share_fetch_machine_name(void);
int32_t map_share_fetch_machine_name(void) { return 0; }
int32_t map_share_fetching(void);
int32_t map_share_fetching(void) { return 0; }
int32_t mcc_identity_disconnect(void);
int32_t mcc_identity_disconnect(void) { return 0; }
int32_t mcc_identity_wire_record(void);
int32_t mcc_identity_wire_record(void) { return 0; }
int32_t mcc_main_network_load_failed(void);
int32_t mcc_main_network_load_failed(void) { return 0; }
int32_t net_monitor_game_message(void);
int32_t net_monitor_game_message(void) { return 0; }
int32_t net_monitor_player_name(void);
int32_t net_monitor_player_name(void) { return 0; }
int32_t network_connection_connect(void);
int32_t network_connection_connect(void) { return 0; }
int32_t network_connection_connected(void);
int32_t network_connection_connected(void) { return 0; }
int32_t network_connection_delete(void);
int32_t network_connection_delete(void) { return 0; }
int32_t network_connection_disconnect(void);
int32_t network_connection_disconnect(void) { return 0; }
int32_t network_connection_going_stale(void);
int32_t network_connection_going_stale(void) { return 0; }
int32_t network_connection_idle(void);
int32_t network_connection_idle(void) { return 0; }
int32_t network_connection_keep_alive(void);
int32_t network_connection_keep_alive(void) { return 0; }
int32_t network_connection_new(void);
int32_t network_connection_new(void) { return 0; }
int32_t network_connection_read(void);
int32_t network_connection_read(void) { return 0; }
int32_t network_connection_silent_milliseconds(void);
int32_t network_connection_silent_milliseconds(void) { return 0; }
int32_t network_game_abort(void);
int32_t network_game_abort(void) { return 0; }
int32_t network_game_client_all_local_players_have_quit(void);
int32_t network_game_client_all_local_players_have_quit(void) { return 0; }
int32_t network_game_generate_join_game_token(void);
int32_t network_game_generate_join_game_token(void) { return 0; }
int32_t network_game_get_random_seed(void);
int32_t network_game_get_random_seed(void) { return 0; }
int32_t network_game_is_splitscreen_local(void);
int32_t network_game_is_splitscreen_local(void) { return 0; }
int32_t network_game_player_is_local(void);
int32_t network_game_player_is_local(void) { return 0; }
int32_t network_game_reset_to_pregame_ui(void);
int32_t network_game_reset_to_pregame_ui(void) { return 0; }
int32_t network_game_server_playing(void);
int32_t network_game_server_playing(void) { return 0; }
unsigned short network_game_server_local_port(void);
unsigned short network_game_server_local_port(void) { return 0x141E; }
long network_game_set_random_seed(void);
long network_game_set_random_seed(void) { return 0; }
long object_iterator_new(void);
long object_iterator_new(void) { return 0; }
long object_iterator_next(void);
long object_iterator_next(void) { return 0; }
long opensauce_maps_join_refusal(void);
long opensauce_maps_join_refusal(void) { return 0; }
long p2p_hardware_id(void);
long p2p_hardware_id(void) { return 0; }
long p2p_joining_host(void);
long p2p_joining_host(void) { return 0; }
long platform_show_message(void);
long platform_show_message(void) { return 0; }
long player_delete(void);
long player_delete(void) { return 0; }
long player_new(void);
long player_new(void) { return 0; }
long player_ui_get_active_player_profile(void);
long player_ui_get_active_player_profile(void) { return 0; }
long player_ui_local_player_wants_to_play_multiplayer(void);
long player_ui_local_player_wants_to_play_multiplayer(void) { return 0; }
long player_ui_get_active_player_profile_index(void);
long player_ui_get_active_player_profile_index(void) { return -1; }
long profile_names_local_game_name(void);
long profile_names_local_game_name(void) { return 0; }
long transport_client_start(void);
long transport_client_start(void) { return 0; }
long transport_network_available(void);
long transport_network_available(void) { return 0; }
long transport_nonce_is_equal(void);
long transport_nonce_is_equal(void) { return 0; }
long ui_widgets_close_all(void);
long ui_widgets_close_all(void) { return 0; }
long update_client_add_player(void);
long update_client_add_player(void) { return 0; }
long update_server_add_player(void);
long update_server_add_player(void) { return 0; }
long network_distributed_mcc_share_message(void);
long network_distributed_mcc_share_message(void) { return 0; }
long stubbs_multiplayer_join_refused(void);
long stubbs_multiplayer_join_refused(void) { return 0; }
long mcc_level_name(void);
long mcc_level_name(void) { return 0; }
long cache_files_map_loadable(void);
long cache_files_map_loadable(void) { return 0; }
long game_precache_new_map_refusable(void);
long game_precache_new_map_refusable(void) { return 0; }
long errors_clear(void);
long errors_clear(void) { return 0; }
long main_goto_main_menu(void);
long main_goto_main_menu(void) { return 0; }
/* the OpenCE compatibility wire's game side (opence_wire_game.c): no host
of this harness reads join features, and the round's note is a log line */
int opence_wire_host_reads_features(void);
int opence_wire_host_reads_features(void) { return 1; }
void opence_wire_note_round(void);
void opence_wire_note_round(void) { }
void opence_wire_client_joined(unsigned word);
void opence_wire_client_joined(unsigned word) { (void)word; }
int opence_wire_host_lobby_status(void);
int opence_wire_host_lobby_status(void) { return 0; }
/* (its roster previews: none asked for, and a page from a host taken as
read, which the wire's own tests check) */
struct network_game_client;
struct opence_wire_preview_target;
struct opence_wire_preview_roster;
struct transport_address;
int opence_wire_preview_update(struct network_game_client *client, struct opence_wire_preview_target const *target,
	struct opence_wire_preview_roster *roster);
int opence_wire_preview_update(struct network_game_client *client, struct opence_wire_preview_target const *target,
	struct opence_wire_preview_roster *roster)
{
	(void)client;
	(void)target;
	(void)roster;
	return 0;
}
void opence_wire_preview_receive(struct transport_address const *source, void const *message, int size);
void opence_wire_preview_receive(struct transport_address const *source, void const *message, int size)
{
	(void)source;
	(void)message;
	(void)size;
}
/* (Shadowrun's console link, shadowrun_network.c: no console host here) */
void shadowrun_network_console_link_client_frame(unsigned char joined, uint32_t host_address, int32_t machine_index);
void shadowrun_network_console_link_client_frame(unsigned char joined, uint32_t host_address, int32_t machine_index)
{
	(void)joined;
	(void)host_address;
	(void)machine_index;
}
unsigned char shadowrun_network_console_host(void);
unsigned char shadowrun_network_console_host(void) { return 0; }
/* (Shadowrun mode, shadowrun_mode.c: off; the listing's log line is Shadowrun's) */
unsigned char shadowrun_mode_active(void);
unsigned char shadowrun_mode_active(void) { return 0; }
/* (the Guide's: no Delta match here) */
unsigned char guide_match_in_game(void);
unsigned char guide_match_in_game(void) { return 0; }
