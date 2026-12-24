#ifndef CHUPA_AI_BLOOD_ABI_H
#define CHUPA_AI_BLOOD_ABI_H
#include "aim.h"
#include "claims.h"
#include "fire_control.h"
#include "utility.h"
#include "traversal.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h> /* IWYU pragma: keep */

float chupa_blood_ai_aim_error_degrees(const struct engine_ai_aim_skill *skill,
    float distance, float seconds_tracked, bool moving);
void chupa_blood_ai_claims_reset(struct engine_ai_claims *table, size_t table_len);
bool chupa_blood_ai_claims_acquire(struct engine_ai_claims *table, size_t table_len,
    uint32_t scope, uint32_t object, uint32_t owner, uint64_t now, uint64_t duration);
bool chupa_blood_ai_claims_held_by_other(const struct engine_ai_claims *table, size_t table_len,
    uint32_t scope, uint32_t object, uint32_t owner, uint64_t now);
void chupa_blood_ai_claims_release(struct engine_ai_claims *table, size_t table_len,
    uint32_t scope, uint32_t object, uint32_t owner);
void chupa_blood_ai_claims_release_owner(struct engine_ai_claims *table, size_t table_len,
    uint32_t scope, uint32_t owner);
bool chupa_blood_ai_fire_control_step(struct engine_ai_fire_control *state, size_t state_len,
    int64_t tick, bool wants_fire, bool tap, int32_t period_ticks, int32_t hold_ticks);
bool chupa_blood_ai_utility_curve_valid(const struct engine_ai_utility_curve *curve);
float chupa_blood_ai_utility_curve_evaluate(const struct engine_ai_utility_curve *curve, float x);
float chupa_blood_ai_utility_weighted(const float *values, size_t values_len,
    const float *weights, size_t weights_len);
bool chupa_blood_ai_utility_config_valid(const struct engine_ai_utility_selector_config *config);
void chupa_blood_ai_utility_selector_init(struct engine_ai_utility_selector *selector,
    size_t selector_len, uint64_t first_decision_tick);
float chupa_blood_ai_utility_hysteresis(const struct engine_ai_utility_selector *selector,
    const struct engine_ai_utility_selector_config *config, uint64_t tick);
uint32_t chupa_blood_ai_utility_select(struct engine_ai_utility_selector *selector,
    size_t selector_len, const struct engine_ai_utility_selector_config *config,
    const float *scores, size_t scores_len, uint64_t tick, bool force,
    uint32_t *chosen, size_t chosen_len);
#endif

uint32_t chupa_blood_ai_intent_begin(uint64_t batch, uint64_t actor, uint64_t tick, uint32_t capacity);
uint32_t chupa_blood_ai_intent_append(uint64_t batch, uint32_t action_kind, uint32_t schema_version,
    uint64_t payload, uint32_t payload_size);
uint32_t chupa_blood_ai_intent_rollback(uint64_t batch, uint32_t retained_count);
uint32_t chupa_blood_ai_intent_execute(uint64_t batch, uint64_t tick, uint64_t report,
    uint64_t context, uint64_t callback);

uint32_t chupa_blood_ai_behavior_validate(uint64_t definition);
uint32_t chupa_blood_ai_behavior_begin(uint64_t state, uint64_t definition);
uint32_t chupa_blood_ai_behavior_step(uint64_t state, uint64_t definition, uint32_t budget,
    uint64_t callbacks);
uint32_t chupa_blood_ai_behavior_cancel(uint64_t state, uint64_t definition, uint64_t callbacks);
uint32_t chupa_blood_ai_behavior_reevaluate(uint64_t state, uint64_t definition,
    uint32_t budget, uint64_t relevant, uint64_t callbacks);

#include "../navigation/navigation.h"
enum engine_ai_nav_status chupa_blood_navigation_begin(uint64_t search, uint64_t graph,
    uint32_t start, uint32_t goal, uint32_t capabilities);
enum engine_ai_nav_status chupa_blood_navigation_step(uint64_t search, uint64_t graph,
    uint32_t budget);
enum engine_ai_nav_status chupa_blood_navigation_result(uint64_t search, uint64_t graph,
    uint64_t route);

uint32_t chupa_host_ai_traversal_availability(uint64_t callback, uint64_t context,
    uint32_t traversal_id, uint32_t source, uint32_t destination);
uint32_t chupa_host_ai_traversal_reserve(uint64_t callback, uint64_t context,
    uint32_t traversal_id, uint32_t source, uint32_t destination,
    uint64_t *reservation, size_t reservation_len);
uint32_t chupa_host_ai_traversal_execute(uint64_t callback, uint64_t context,
    uint32_t traversal_id, uint32_t source, uint32_t destination, uint64_t reservation);
void chupa_host_ai_traversal_release(uint64_t callback, uint64_t context,
    uint32_t traversal_id, uint64_t reservation, uint32_t reason);
bool chupa_blood_ai_traversal_begin(uint64_t state, uint64_t graph, uint64_t route,
    uint32_t capabilities);
bool chupa_blood_ai_traversal_target_node(uint64_t state, uint64_t graph,
    uint64_t target_node);
uint32_t chupa_blood_ai_traversal_step(uint64_t state, uint64_t graph,
    uint64_t resource_revision, uint32_t capabilities, bool target_reached,
    uint64_t callbacks, uint64_t context);
uint32_t chupa_blood_ai_traversal_cancel(uint64_t state, uint64_t callbacks,
    uint64_t context);

void chupa_blood_ai_behavior_intent_state_init(uint64_t state);
uint32_t chupa_blood_ai_behavior_intent_emit(uint64_t emitter, uint32_t action_kind,
    uint32_t schema_version, uint64_t payload, uint32_t payload_size);
uint32_t chupa_blood_ai_behavior_intent_step(uint64_t bridge_state, uint64_t behavior_state,
    uint64_t definition, uint32_t work_budget, uint64_t callbacks, uint64_t wrapped,
    uint64_t emitter, uint64_t batch, uint64_t result);
uint32_t chupa_blood_ai_behavior_intent_reevaluate(uint64_t bridge_state,
    uint64_t behavior_state, uint64_t definition, uint32_t scan_budget,
    uint64_t callbacks, uint64_t wrapped, uint64_t relevant, uint64_t emitter,
    uint64_t batch, uint64_t result);
uint32_t chupa_blood_ai_behavior_intent_cancel(uint64_t bridge_state,
    uint64_t behavior_state, uint64_t definition, uint64_t callbacks,
    uint64_t wrapped, uint64_t emitter, uint64_t batch);
uint32_t chupa_blood_ai_rng32_seed(uint64_t state, uint64_t seed, uint64_t stream);
uint32_t chupa_blood_ai_rng32_next(uint64_t state, uint64_t value);
uint32_t chupa_blood_ai_rng32_bounded(uint64_t state, uint32_t bound, uint64_t value);
