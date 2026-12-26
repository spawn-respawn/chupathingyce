/*
BOT_NAVIGATION.C

port: normal bots' BSP navigation and lane policy. The old start-location graph
is too sparse to represent walls, passages or the spaces between starts. This
adapter routes over CE's validated walkable collision surfaces, checking each
route edge with the spawned biped's live collision capsule before moving.

Each active bot owns one bounded route; its searches queue for four shared
workspaces (source/engine_ai/surface_navigation_jobs.h), which together place at most
four searches' endpoints, expand at most 64 polygons and string-pull one found
route per tick, however many bots there are. A blocked route waits for a
bounded interval, marks one polygon temporarily unavailable and replans. Team
bots patrol three lanes:
pairs travel together in a lane, with opposite lateral offsets, and pairs in a
lane occupy near/far positions. No map tags are changed and no movement bypasses
Halo physics.
*/

/* ---------- headers */

#include "../../cseries/cseries.h"
#include "game.h"
#include "game_engine.h"
#include "players_runtime.h"
#include "../../scenario/scenario_definitions.h"
#include "../../objects/objects.h"
#include "../../units/units.h"
#include "../../units/biped_definitions.h"
#include "../../units/bipeds.h"
#include "real_math.h"
#include "navigation_world.h"
#include "map_anchors.h"
#include "bot_navigation.h"
#include "bot_route_solver_ce.h"
#include "bot_movement.h"

/* port/linux/src/platform.h's */
void platform_log(char const *format, ...);

#ifdef HALO_FEATURE_BOTS

/* ---------- constants */

enum
{
	BOT_NAVIGATION_TICKS_PER_METRE = TICKS_PER_SECOND, /* (bots walk faster than 1 m/s) */
	BOT_NAVIGATION_PROGRESS_TICKS = TICKS_PER_SECOND,
	BOT_NAVIGATION_REPLAN_DISTANCE = 12,
	BOT_NAVIGATION_REQUEST_TICKS = (TICKS_PER_SECOND + 9) / 10, /* recovered 0.1s timer */
	BOT_NAVIGATION_GOAL_ATTEMPTS = 16,
	BOT_NAVIGATION_WAYPOINT_LOOKAHEAD = 6,
};

#define BOT_NAVIGATION_MINIMUM_GOAL_DISTANCE 12.f
#define BOT_NAVIGATION_LANE_SIDE_OFFSET 2.5f
#define BOT_NAVIGATION_NEAR_PROGRESS 0.48f
#define BOT_NAVIGATION_FAR_PROGRESS 0.82f

/* Bot queries and routes are keyed to the BSP resource only, not to the global
obstacle revision: one bot's temporary blockage must not discard every other
bot's route. Each bot checks its own next polygons instead (bot_nav_follow). */
#define BOT_NAVIGATION_ROUTE_OBSTACLES 0
#define BOT_NAVIGATION_BLOCK_LOOKAHEAD 6
/* An airborne bot, or a target in a seat or mid-jump, is above the floor it will
land on: look down this far, in bands of half the projection height; a point
against a wall or on a seam may move this far toward a usable polygon. */
#define BOT_NAVIGATION_GROUND_DEPTH 3.f
#define BOT_NAVIGATION_GROUND_HORIZONTAL 1.f

/* ---------- private prototypes */

static real bot_nav_abs(real value);
static real bot_nav_horizontal_distance(struct sn_point a, struct sn_point b);
static real bot_nav_distance(struct sn_point a, struct sn_point b);
static struct sn_point bot_nav_position(int32_t unit_index);
static boolean bot_nav_client(struct bot_navigation_agent const *agent, uint32_t *client);
static boolean bot_nav_refresh(struct bot_navigation_agent *agent, struct sn_point start,
	struct sn_point goal);
static boolean bot_nav_lane_axis(int32_t team_index, real_point3d *home,
	real *forward_x, real *forward_y, real *length);
static uint32_t bot_nav_start_component(struct bot_navigation_agent *agent,
	struct sn_resource const *resource, struct sn_point start);
static struct sn_point bot_nav_ground(struct sn_resource const *resource,
	struct sn_point point);
static boolean bot_nav_lane_goal(struct bot_navigation_agent *agent,
	struct sn_resource const *resource, struct sn_point start, struct sn_point *goal);
static boolean bot_nav_random_goal(struct bot_navigation_agent *agent,
	struct sn_resource const *resource, struct sn_point start,
	struct engine_ai_rng32_state *rng, struct sn_point *goal);
static enum bot_navigation_result bot_nav_route_step(struct bot_navigation_agent *agent,
	int32_t unit_index, struct sn_point goal, real speed, real arrival_distance,
	boolean patrol, struct bot_navigation_command *command);
static void bot_nav_log_failure(struct bot_navigation_agent *agent,
	struct sn_resource const *resource, enum sn_status status,
	struct sn_jobs_diagnostics const *query);
static boolean bot_nav_install(struct bot_navigation_agent *agent,
	int32_t unit_index, struct sn_resource const *resource, struct sn_point origin);
static enum bot_navigation_result bot_nav_search(struct bot_navigation_agent *agent,
	int32_t unit_index, struct sn_resource const *resource, struct sn_point start);
static enum bot_navigation_result bot_nav_stuck(struct bot_navigation_agent *agent,
	struct sn_resource const *resource, struct sn_point origin, boolean patrol,
	char const *reason);
static enum bot_navigation_result bot_nav_follow(struct bot_navigation_agent *agent,
	int32_t unit_index, struct sn_resource const *resource, struct sn_point origin,
	real speed, real arrival_distance, boolean patrol, struct bot_navigation_command *command);

/* ---------- public code */

void bot_navigation_reset_all(void)
{
	bot_route_solver_ce_reset();
}

void bot_navigation_update(void)
{
	bot_route_solver_ce_update();
}

void bot_navigation_agent_initialize(
	struct bot_navigation_agent *agent,
	short bot_number,
	int32_t team_index,
	int32_t team_rank)
{
	int32_t squad;

	if (!agent)
		return;
	/* (a request left by this slot's last bot is not this one's) */
	if (bot_number > 0 && bot_number <= BOT_NAVIGATION_AGENTS_MAX)
	{
		bot_route_solver_ce_cancel((uint32_t)(bot_number - 1), 0);
	}
	csmemset(agent, 0, sizeof(*agent));
	agent->bot_number = bot_number;
	agent->team_index = team_index;
	agent->team_rank = team_rank;
	agent->lane_index = NONE;
	agent->progress_tick = NONE;
	agent->reach_distance_squared = 0.2025f; /* provisional CE profile default */
	if (team_index == NONE || team_rank < 0)
		return;

	squad = team_rank / BOT_NAVIGATION_SQUAD_SIZE;
	agent->lane_index = (short)(squad % BOT_NAVIGATION_LANES);
	agent->squad_index = squad / BOT_NAVIGATION_LANES;
	agent->lane_phase = (short)(agent->squad_index % 2);
	agent->lane_side = team_rank % BOT_NAVIGATION_SQUAD_SIZE == 0 ? -1 : 1;
	agent->lane_assigned = TRUE;
}

void bot_navigation_agent_reset_path(
	struct bot_navigation_agent *agent)
{
	uint32_t client;

	if (!agent)
		return;
	if (bot_nav_client(agent, &client))
	{
		bot_route_solver_ce_cancel(client, agent->search_token);
	}
	if (agent->searching)
	{
		platform_log("bots: bot %d surface %s search abandoned after %d ticks",
			agent->bot_number, agent->patrol_goal ? "patrol" : "tactical",
			game_time_get() - agent->search_tick);
	}
	agent->searching = FALSE;
	agent->following = FALSE;
	agent->goal_valid = FALSE;
	agent->waypoint = 0;
	agent->route.count = 0;
	agent->progress_tick = NONE;
	agent->stuck_count = 0;
}

enum bot_navigation_result bot_navigation_agent_move_to(
	struct bot_navigation_agent *agent,
	int32_t unit_index,
	struct sn_point goal,
	real speed,
	real arrival_distance,
	struct bot_navigation_command *command)
{
	if (!agent || !command)
		return BOT_NAVIGATION_FAILED;
	csmemset(command, 0, sizeof(*command));
	return bot_nav_route_step(agent, unit_index, goal, speed, arrival_distance,
		FALSE, command);
}

enum bot_navigation_result bot_navigation_agent_roam(
	struct bot_navigation_agent *agent,
	int32_t unit_index,
	struct engine_ai_rng32_state *rng,
	struct bot_navigation_command *command)
{
	struct sn_resource const *resource;
	struct sn_point start;
	struct sn_point goal;
	boolean selected;
	enum bot_navigation_result result;

	if (!agent || !rng || !command)
		return BOT_NAVIGATION_FAILED;
	csmemset(command, 0, sizeof(*command));
	resource = navigation_world_resource();
	if (!resource)
		return BOT_NAVIGATION_UNAVAILABLE;

	if (agent->searching || agent->following)
		goal = agent->goal;
	else
	{
		start = bot_nav_position(unit_index);
		selected = agent->lane_assigned ?
			bot_nav_lane_goal(agent, resource, start, &goal) :
			bot_nav_random_goal(agent, resource, start, rng, &goal);
		if (!selected)
			return BOT_NAVIGATION_FAILED;
		agent->goal = goal;
		agent->goal_valid = TRUE;
	}

	result = bot_nav_route_step(agent, unit_index, goal, 1.f, 0.6f, TRUE, command);
	if (result == BOT_NAVIGATION_FAILED && agent->lane_assigned)
		agent->lane_phase = (short)(1 - agent->lane_phase);
	return result;
}

/* ---------- private code: positions and lane targets */

static real bot_nav_abs(
	real value)
{
	return value < 0.f ? -value : value;
}

static real bot_nav_horizontal_distance(
	struct sn_point a,
	struct sn_point b)
{
	real x = a.x - b.x;
	real y = a.y - b.y;

	return square_root(x * x + y * y);
}

static real bot_nav_distance(
	struct sn_point a,
	struct sn_point b)
{
	real x = a.x - b.x;
	real y = a.y - b.y;
	real z = a.z - b.z;

	return square_root(x * x + y * y + z * z);
}

/* An agent's scheduler client: its bot number less one. */
static boolean bot_nav_client(
	struct bot_navigation_agent const *agent,
	uint32_t *client)
{
	if (agent->bot_number <= 0 || agent->bot_number > BOT_NAVIGATION_AGENTS_MAX)
		return FALSE;
	*client = (uint32_t)(agent->bot_number - 1);
	return TRUE;
}

/* A queued search takes the bot's new position and goal in place, keeping
its turn; FALSE once it has begun. */
static boolean bot_nav_refresh(
	struct bot_navigation_agent *agent,
	struct sn_point start,
	struct sn_point goal)
{
	uint32_t client;

	return bot_nav_client(agent, &client) &&
		bot_route_solver_ce_refresh(client, agent->search_token, start, goal);
}

/* Surface-navigation points use the ground-foot coordinate, not the pill's
centered origin. This is the same adjustment as the verified Bot 1 probe. */
static struct sn_point bot_nav_position(
	int32_t unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct biped_definition *definition = biped_definition_get(unit->definition_index);
	real_point3d origin;
	struct sn_point point;

	object_get_origin(unit_index, &origin);
	if (TEST_FLAG(definition->biped.flags, _biped_pill_centered_at_origin_bit))
		origin.z -= definition->biped.collision_radius;
	point.x = origin.x;
	point.y = origin.y;
	point.z = origin.z;
	return point;
}

/* The direction of advance runs from this team's base to the enemy's: their
CTF flags, which a map places in its bases whatever the game type. A map with
no flags falls back to the average team start locations, which on a map like
Blood Gulch are spread far from the bases (a 22.6 m axis between flags 97.6 m
apart), so the flags come first. */
boolean bot_navigation_team_bases(
	int32_t team_index,
	real_point3d *home,
	real_point3d *enemy)
{
	short count = player_get_starting_location_count();
	short index;
	int32_t enemy_team = team_index == 0 ? 1 : 0;
	int32_t home_count = 0;
	int32_t enemy_count = 0;

	if (!home || !enemy || (team_index != 0 && team_index != 1))
		return FALSE;
	csmemset(home, 0, sizeof(*home));
	csmemset(enemy, 0, sizeof(*enemy));
	if (map_anchors_team_base(team_index, home) && map_anchors_team_base(enemy_team, enemy))
		return TRUE;
	csmemset(home, 0, sizeof(*home));
	csmemset(enemy, 0, sizeof(*enemy));
	/* (at most the scenario's starting locations, a tag block's count) */
	for (index = 0; index < count; index++)
	{
		struct player_starting_location const *location = player_get_starting_location(index);

		if (!location)
			continue;
		if (location->team_index == team_index)
		{
			home->x += location->position.x;
			home->y += location->position.y;
			home->z += location->position.z;
			home_count++;
		}
		else if (location->team_index == enemy_team)
		{
			enemy->x += location->position.x;
			enemy->y += location->position.y;
			enemy->z += location->position.z;
			enemy_count++;
		}
	}
	if (home_count == 0 || enemy_count == 0)
		return FALSE;
	home->x /= (real)home_count;
	home->y /= (real)home_count;
	home->z /= (real)home_count;
	enemy->x /= (real)enemy_count;
	enemy->y /= (real)enemy_count;
	enemy->z /= (real)enemy_count;
	return TRUE;
}

static boolean bot_nav_lane_axis(
	int32_t team_index,
	real_point3d *home,
	real *forward_x,
	real *forward_y,
	real *length)
{
	real_point3d enemy;
	real dx;
	real dy;

	if (!bot_navigation_team_bases(team_index, home, &enemy))
		return FALSE;
	dx = enemy.x - home->x;
	dy = enemy.y - home->y;
	*length = square_root(dx * dx + dy * dy);
	if (*length < 1.f)
		return FALSE;
	*forward_x = dx / *length;
	*forward_y = dy / *length;
	return TRUE;
}

/* Find the floor below a point, or a usable point within 1 m when the point
lies at a wall or seam. The route's collision checks still decide whether the
projected endpoint can be approached. Failed projection leaves it unchanged. */
static struct sn_point bot_nav_ground(
	struct sn_resource const *resource,
	struct sn_point point)
{
	struct sn_point projected;
	uint32_t polygon;

	return sn_project_near(resource, point, BOT_NAVIGATION_GROUND_DEPTH, 1.f, &polygon, &projected) ==
		SN_FOUND ? projected : point;
}

/* The static component the bot stands in. Goals outside it cannot be reached
whatever the collision checks say, so they are never selected. */
static uint32_t bot_nav_start_component(
	struct bot_navigation_agent *agent,
	struct sn_resource const *resource,
	struct sn_point start)
{
	uint32_t polygon;
	struct sn_point projected;

	if (sn_project(resource, bot_nav_ground(resource, start), &polygon, &projected) != SN_FOUND)
	{
		platform_log("bots: bot %d patrol goal not chosen: start (%.1f %.1f %.1f) does not project "
			"(bad-start)", agent->bot_number, start.x, start.y, start.z);
		return SN_NONE;
	}
	return sn_component(resource, polygon);
}

/* Pick a walkable surface near this bot's lane and assigned depth, among the
polygons the bot can reach (same static component, center projectable). */
static boolean bot_nav_lane_goal(
	struct bot_navigation_agent *agent,
	struct sn_resource const *resource,
	struct sn_point start,
	struct sn_point *goal)
{
	real_point3d home;
	real forward_x;
	real forward_y;
	real length;
	real lateral_min = 0.f;
	real lateral_max = 0.f;
	real desired_progress;
	real desired_lateral;
	real best_cost = 100000000.f;
	real actual_progress;
	real actual_lateral;
	real unfiltered_cost = 100000000.f;
	uint32_t best = SN_NONE;
	uint32_t unfiltered = SN_NONE;
	uint32_t component;
	uint32_t index;
	boolean first = TRUE;

	if (!bot_nav_lane_axis(agent->team_index, &home, &forward_x, &forward_y, &length))
		return FALSE;
	component = bot_nav_start_component(agent, resource, start);
	if (component == SN_NONE)
		return FALSE;
	/* Lane widths span the reachable ground, not walls or separate floors. */
	for (index = 0; index < resource->polygon_count; index++)
	{
		struct sn_point center = resource->polygons[index].center;
		real lateral = -(center.x - home.x) * forward_y + (center.y - home.y) * forward_x;

		if (sn_component(resource, index) != component)
			continue;

		if (first || lateral < lateral_min)
			lateral_min = lateral;
		if (first || lateral > lateral_max)
			lateral_max = lateral;
		first = FALSE;
	}
	if (first)
		return FALSE;

	desired_progress = length * (agent->lane_phase ?
		BOT_NAVIGATION_FAR_PROGRESS : BOT_NAVIGATION_NEAR_PROGRESS);
	desired_lateral = lateral_min + (lateral_max - lateral_min) *
		((real)agent->lane_index + 0.5f) / BOT_NAVIGATION_LANES;
	desired_lateral += (real)agent->lane_side * BOT_NAVIGATION_LANE_SIDE_OFFSET;
	for (index = 0; index < resource->polygon_count; index++)
	{
		struct sn_point center = resource->polygons[index].center;
		real progress = (center.x - home.x) * forward_x + (center.y - home.y) * forward_y;
		real lateral = -(center.x - home.x) * forward_y + (center.y - home.y) * forward_x;
		real cost = bot_nav_abs(progress - desired_progress) +
			2.f * bot_nav_abs(lateral - desired_lateral) +
			0.25f * bot_nav_abs(center.z - home.z);

		if (progress < 0.f || progress > length * 1.2f)
			cost += length * 2.f;
		if (bot_nav_horizontal_distance(start, center) < BOT_NAVIGATION_MINIMUM_GOAL_DISTANCE)
			cost += length;
		if (cost < unfiltered_cost)
		{
			unfiltered_cost = cost;
			unfiltered = index;
		}
		if (sn_component(resource, index) == component && cost < best_cost)
		{
			best_cost = cost;
			best = index;
		}
	}
	if (best == SN_NONE)
	{
		platform_log("bots: bot %d lane target team %d lane %d: no reachable polygon in component %u",
			agent->bot_number, agent->team_index, agent->lane_index, (uint32_t)component);
		return FALSE;
	}
	if (unfiltered != best)
	{
		/* Record why the geometrically preferred polygon was not used. */
		platform_log("bots: bot %d lane target team %d lane %d rejected polygon %u (%.1f %.1f %.1f): %s",
			agent->bot_number, agent->team_index, agent->lane_index, (uint32_t)unfiltered,
			resource->polygons[unfiltered].center.x, resource->polygons[unfiltered].center.y,
			resource->polygons[unfiltered].center.z,
			sn_component(resource, unfiltered) == SN_NONE ? "center-unusable" : "disconnected");
	}
	*goal = resource->polygons[best].center;
	actual_progress = (goal->x - home.x) * forward_x + (goal->y - home.y) * forward_y;
	actual_lateral = -(goal->x - home.x) * forward_y + (goal->y - home.y) * forward_x;
	platform_log("bots: bot %d lane target team %d lane %d phase %d home (%.1f %.1f) "
		"axis (%.2f %.2f) length %.1f cross %.1f..%.1f want %.1f/%.1f "
		"got %.1f/%.1f goal (%.1f %.1f %.1f) polygon %u component %u", agent->bot_number,
		agent->team_index, agent->lane_index, agent->lane_phase, home.x, home.y, forward_x, forward_y,
		length, lateral_min, lateral_max, desired_progress, desired_lateral,
		actual_progress, actual_lateral, goal->x, goal->y, goal->z, (uint32_t)best,
		(uint32_t)component);
	return TRUE;
}

static boolean bot_nav_random_goal(
	struct bot_navigation_agent *agent,
	struct sn_resource const *resource,
	struct sn_point start,
	struct engine_ai_rng32_state *rng,
	struct sn_point *goal)
{
	uint32_t attempt;
	uint32_t component;

	if (resource->polygon_count == 0)
		return FALSE;
	component = bot_nav_start_component(agent, resource, start);
	if (component == SN_NONE)
		return FALSE;
	for (attempt = 0; attempt < BOT_NAVIGATION_GOAL_ATTEMPTS; attempt++)
	{
		uint32_t candidate = 0;

		if (engine_ai_rng32_bounded(rng, resource->polygon_count, &candidate) != ENGINE_AI_RNG32_OK)
			return FALSE;
		if (sn_component(resource, candidate) == component &&
			bot_nav_horizontal_distance(start, resource->polygons[candidate].center) >=
			BOT_NAVIGATION_MINIMUM_GOAL_DISTANCE)
		{
			*goal = resource->polygons[candidate].center;
			return TRUE;
		}
	}
	return FALSE;
}

/* ---------- private code: bounded route search and following */

static enum bot_navigation_result bot_nav_route_step(
	struct bot_navigation_agent *agent,
	int32_t unit_index,
	struct sn_point goal,
	real speed,
	real arrival_distance,
	boolean patrol,
	struct bot_navigation_command *command)
{
	struct sn_resource const *resource;
	struct sn_point origin = bot_nav_position(unit_index);
	enum bot_navigation_result result;

	if ((agent->searching || agent->following) && agent->patrol_goal != patrol)
		bot_navigation_agent_reset_path(agent);
	agent->patrol_goal = patrol;
	if (patrol)
		agent->goal = goal;
	/* A flag/item directly below a roof is not reached from that roof.
	   Match the follower's floor tolerance before accepting XY proximity. */
	if (!patrol && bot_nav_horizontal_distance(origin, goal) <= arrival_distance &&
		bot_nav_abs(origin.z - goal.z) < 0.35f)
	{
		bot_navigation_agent_reset_path(agent);
		return BOT_NAVIGATION_ARRIVED;
	}

	resource = navigation_world_resource();
	if (!resource)
		return BOT_NAVIGATION_UNAVAILABLE;
	/* (a search still queued takes a moving target's new position without
	losing its turn; one under way, or a route, replans once it is far off) */
	if (agent->searching && bot_nav_refresh(agent, origin, goal))
		agent->goal = goal;
	else if ((agent->searching || agent->following) &&
		bot_nav_distance(agent->goal, goal) > BOT_NAVIGATION_REPLAN_DISTANCE)
	{
		bot_navigation_agent_reset_path(agent);
	}
	if (!agent->searching && !agent->following)
	{
		agent->goal = goal;
		agent->goal_valid = TRUE;
		return bot_nav_search(agent, unit_index, resource, origin);
	}
	if (agent->searching)
	{
		result = bot_nav_search(agent, unit_index, resource, origin);
		if (result != BOT_NAVIGATION_MOVING)
			return result;
	}
	result = bot_nav_follow(agent, unit_index, resource, origin, speed, arrival_distance, patrol, command);
	/* Finishing a route is not reaching the current tactical goal. A target
	may have moved less than the replan threshold, or projection repaired its
	endpoint. Only the proximity test above can report tactical arrival. */
	if (!patrol && result == BOT_NAVIGATION_ARRIVED)
	{
		agent->goal = goal;
		agent->goal_valid = TRUE;
		return bot_nav_search(agent, unit_index, resource, origin);
	}
	return result;
}

/* One line per failed search. The kind separates an endpoint that does not
project (bad-start, bad-goal), endpoints in different static components
(disconnected), and a search refused by collision checks within one component
(clearance: at the start or goal segment, or rejected-edges between polygons;
static geometry and transient occupants are not distinguished). Polygon pairs
let a log reader count distinct failures apart from retries of the same goal.
The points are where the search placed its endpoints, or, for one it could
not place, where it was asked to begin or end. */
static void bot_nav_log_failure(
	struct bot_navigation_agent *agent,
	struct sn_resource const *resource,
	enum sn_status status,
	struct sn_jobs_diagnostics const *query)
{
	char const *kind = sn_status_name(status);

	if (status == SN_NO_PATH)
		kind = query->start_rejected && query->goal_rejected ? "clearance-start-goal" :
			query->start_rejected ? "clearance-start" :
			query->goal_rejected ? "clearance-goal" : "clearance-edges";
	platform_log("bots: bot %d surface %s search failed: %s kind %s start (%.1f %.1f %.1f) "
		"polygon %d component %d goal (%.1f %.1f %.1f) polygon %d component %d "
		"rejected-edges %u slices %u", agent->bot_number, agent->patrol_goal ? "patrol" : "tactical",
		sn_status_name(status), kind, query->start_point.x, query->start_point.y, query->start_point.z,
		query->start == SN_NONE ? -1L : (int32_t)query->start,
		query->start == SN_NONE ? -1L : (int32_t)sn_component(resource, query->start),
		query->goal_point.x, query->goal_point.y, query->goal_point.z,
		query->goal == SN_NONE ? -1L : (int32_t)query->goal,
		query->goal == SN_NONE ? -1L : (int32_t)sn_component(resource, query->goal),
		(uint32_t)query->rejected_edges, (uint32_t)query->steps);
}

/* Ask the shared scheduler for a route from start to agent->goal, or collect
its answer. A request waits its turn for a workspace (WAITING); its route
comes back string-pulled with the same collision checks as the search. */
static enum bot_navigation_result bot_nav_search(
	struct bot_navigation_agent *agent,
	int32_t unit_index,
	struct sn_resource const *resource,
	struct sn_point start)
{
	struct sn_jobs_diagnostics diagnostics = {0};
	enum sn_status status;
	uint32_t client;
	int32_t now = game_time_get();

	if (!bot_nav_client(agent, &client))
		return BOT_NAVIGATION_FAILED;
	if (agent->searching && !bot_route_solver_ce_active(client, agent->search_token))
	{
		/* (dropped by a reset of the scheduler: ask again, at the back) */
		platform_log("bots: bot %d surface %s search request lost after %d ticks; asking again",
			agent->bot_number, agent->patrol_goal ? "patrol" : "tactical", now - agent->search_tick);
		agent->searching = FALSE;
	}
	if (!agent->searching)
	{
		/* Request throttling is not a universal movement/decision update rate.
		A rewound host clock cannot leave a timer armed in the old future. */
		if (agent->next_request_tick > now + BOT_NAVIGATION_REQUEST_TICKS)
			agent->next_request_tick = now;
		if (now < agent->next_request_tick)
			return BOT_NAVIGATION_WAITING;
		/* Allocation is not installation. All upstream route production lives
		in the explicitly temporary CE adapter, not the recovered follower. */
		agent->search_token = bot_route_solver_ce_begin(client, unit_index, resource,
			start, agent->goal, agent->patrol_goal != 0);
		if (!agent->search_token)
		{
			platform_log("bots: bot %d surface %s search not queued: start (%.1f %.1f %.1f) "
				"goal (%.1f %.1f %.1f)", agent->bot_number, agent->patrol_goal ? "patrol" : "tactical",
				start.x, start.y, start.z, agent->goal.x, agent->goal.y, agent->goal.z);
			bot_navigation_agent_reset_path(agent);
			return BOT_NAVIGATION_FAILED;
		}
		agent->searching = TRUE;
		agent->next_request_tick = now + BOT_NAVIGATION_REQUEST_TICKS;
		agent->search_tick = now;
		return BOT_NAVIGATION_WAITING;
	}
	status = bot_route_solver_ce_poll(client, agent->search_token, unit_index,
		resource, &agent->route, &diagnostics);
	if (status == SN_RUNNING)
		return BOT_NAVIGATION_WAITING;
	agent->searching = FALSE; /* (finished, not abandoned) */
	if (status != SN_FOUND)
	{
		bot_nav_log_failure(agent, resource, status, &diagnostics);
		bot_navigation_agent_reset_path(agent);
		return BOT_NAVIGATION_FAILED;
	}

	if (!bot_nav_install(agent, unit_index, resource, start))
	{
		bot_navigation_agent_reset_path(agent);
		return BOT_NAVIGATION_FAILED;
	}
	agent->search_tick = now - agent->search_tick;
	agent->progress_tick = now;
	agent->progress_position = start;
	agent->stuck_count = 0;
	platform_log("bots: bot %d team %d lane %d squad %d surface %s route goal "
		"(%.1f %.1f %.1f) waypoints %u search %d ticks, %u slices", agent->bot_number,
		agent->team_index, agent->lane_index, agent->squad_index,
		agent->patrol_goal ? "patrol" : "tactical",
		agent->route.points[agent->route.count - 1].x,
		agent->route.points[agent->route.count - 1].y,
		agent->route.points[agent->route.count - 1].z, (uint32_t)agent->route.count,
		agent->search_tick, (uint32_t)diagnostics.steps);
	return BOT_NAVIGATION_MOVING;
}

/* Installation is distinct from submitting a request. Rejoin a nearby segment
only within the current convex floor polygon and after a capsule check: a
clear ray alone does not establish floor support across a gap. The six-segment
cap is CE policy, not a recovered Infinite constant. */
static boolean bot_nav_install(
	struct bot_navigation_agent *agent,
	int32_t unit_index,
	struct sn_resource const *resource,
	struct sn_point origin)
{
	uint32_t polygon;
	uint32_t index;
	struct sn_point projected;
	real best = 4.f; /* Only rejoin segments within two metres. */

	agent->following = FALSE;
	if (agent->route.count == 0 || agent->route.count > SN_WAYPOINTS_MAX ||
		!sn_route_current(&agent->route, resource, BOT_NAVIGATION_ROUTE_OBSTACLES))
		return FALSE;
	agent->waypoint = agent->route.count > 1 ? 1 : 0;
	agent->waypoint_deadline = NONE;
	agent->occupant_wait_ticks = 0;
	agent->jump_waypoint = SN_NONE;
	agent->jump_active = FALSE;
	agent->jump_airborne = FALSE;
	if (sn_project(resource, origin, &polygon, &projected) == SN_FOUND)
	{
		for (index = 1; index < agent->route.count &&
			index <= BOT_NAVIGATION_WAYPOINT_LOOKAHEAD; index++)
		{
			struct sn_point a = agent->route.points[index - 1];
			struct sn_point b = agent->route.points[index];
			real dx = b.x - a.x;
			real dy = b.y - a.y;
			real length_squared = dx * dx + dy * dy;
			real fraction;
			real distance_squared;

			if (agent->route.polygons[index - 1] != polygon ||
				agent->route.polygons[index] != polygon || length_squared < 0.0001f)
				continue;
			fraction = PIN(((origin.x - a.x) * dx + (origin.y - a.y) * dy) /
				length_squared, 0.f, 1.f);
			dx = origin.x - (a.x + fraction * dx);
			dy = origin.y - (a.y + fraction * dy);
			distance_squared = dx * dx + dy * dy;
			if (distance_squared >= best ||
				!navigation_world_search_clear(&unit_index, origin, polygon, b, polygon))
				continue;
			best = distance_squared;
			agent->waypoint = index;
		}
	}
	agent->following = TRUE;
	return TRUE;
}

static enum bot_navigation_result bot_nav_follow(
	struct bot_navigation_agent *agent,
	int32_t unit_index,
	struct sn_resource const *resource,
	struct sn_point origin,
	real speed,
	real arrival_distance,
	boolean patrol,
	struct bot_navigation_command *command)
{
	struct sn_point target;
	uint32_t polygon;
	uint32_t index;
	struct sn_point direction;
	int32_t now = game_time_get();
	int32_t ignored_unit = unit_index;

	if (!agent->following || !sn_route_current(&agent->route, resource,
		BOT_NAVIGATION_ROUTE_OBSTACLES))
	{
		bot_navigation_agent_reset_path(agent);
		return BOT_NAVIGATION_FAILED;
	}
	if (agent->jump_active)
	{
		boolean airborne = TEST_FLAG(biped_get(unit_index)->biped.flags, _biped_airborne_bit);
		if (airborne)
			agent->jump_airborne = TRUE;
		else if (agent->jump_airborne || now - agent->jump_tick > 3)
		{
			struct sn_point landing = agent->route.points[agent->jump_waypoint];
			platform_log("bots: bot %d short jump %s waypoint %u horizontal %.2f vertical %.2f",
				agent->bot_number, agent->jump_airborne ? "landed" : "not-started",
				(uint32_t)agent->jump_waypoint, bot_nav_horizontal_distance(origin, landing),
				bot_nav_abs(origin.z - landing.z));
			agent->jump_active = FALSE;
		}
	}
	/* Bot-specific recovery compares squared distance to an already-squared
	active-profile threshold and advances ONE point per update. No CE
	"passed corner" heuristic or ordinary-AI segment completion predicate. */
	if (agent->waypoint < agent->route.count)
	{
		real threshold = agent->reach_distance_squared;
		if (!patrol && agent->waypoint + 1 == agent->route.count)
			threshold = MIN(threshold, arrival_distance * arrival_distance);
		if (bot_movement_point_reached(origin, agent->route.points[agent->waypoint],
			threshold, false))
			agent->waypoint++;
	}
	if (agent->waypoint >= agent->route.count)
	{
		struct sn_point end = agent->route.points[agent->route.count - 1];

		platform_log("bots: bot %d team %d lane %d surface %s arrived goal (%.1f %.1f %.1f) "
			"at (%.1f %.1f %.1f) error %.2f waypoints %u", agent->bot_number, agent->team_index,
			agent->lane_index, patrol ? "patrol" : "tactical", end.x, end.y, end.z,
			origin.x, origin.y, origin.z, bot_nav_horizontal_distance(origin, end),
			(uint32_t)agent->route.count);
		bot_navigation_agent_reset_path(agent);
		if (patrol && agent->lane_assigned)
			agent->lane_phase = (short)(1 - agent->lane_phase);
		return BOT_NAVIGATION_ARRIVED;
	}

	/* Replan only when a blockage lies on this bot's own next few corridor
	polygons. The bot is somewhere between the previous waypoint's polygon and
	this one's; the first of those is skipped, being usually the one underfoot. */
	index = agent->waypoint > 0 ? agent->route.corridor_index[agent->waypoint - 1] + 1U : 1U;
	for (; index < agent->route.corridor_count &&
		index <= (uint32_t)agent->route.corridor_index[agent->waypoint] + BOT_NAVIGATION_BLOCK_LOOKAHEAD;
		index++)
	{
		if (navigation_world_polygon_blocked(agent->route.corridor[index]))
		{
			platform_log("bots: bot %d surface route crosses blocked polygon %u; replanning",
				agent->bot_number, (uint32_t)agent->route.corridor[index]);
			bot_navigation_agent_reset_path(agent);
			return BOT_NAVIGATION_FAILED;
		}
	}

	if (agent->progress_tick == NONE)
	{
		agent->progress_tick = now;
		agent->progress_position = origin;
	}
	else if (now - agent->progress_tick >= BOT_NAVIGATION_PROGRESS_TICKS)
	{
		if (bot_nav_distance(origin, agent->progress_position) < 0.5f)
			agent->stuck_count++;
		else
			agent->stuck_count = 0;
		agent->progress_tick = now;
		agent->progress_position = origin;
		if (agent->stuck_count >= 2)
			return bot_nav_stuck(agent, resource, origin, patrol, "no movement");
	}

	/* Displacement alone misses a bot that circles or slides beside a waypoint
	it cannot reach: each waypoint gets two seconds plus walking time. */
	target = agent->route.points[agent->waypoint];
	if (agent->waypoint_deadline == NONE || agent->deadline_waypoint != agent->waypoint)
	{
		agent->deadline_waypoint = agent->waypoint;
		agent->occupant_wait_ticks = 0;
		agent->waypoint_deadline = now + 2 * TICKS_PER_SECOND +
			(int32_t)(bot_nav_distance(origin, target) * BOT_NAVIGATION_TICKS_PER_METRE);
	}
	else if (now > agent->waypoint_deadline)
	{
		platform_log("bots: bot %d waypoint %u/%u not reached: at (%.1f %.1f %.1f) "
			"waypoint (%.1f %.1f %.1f) horizontal %.2f vertical %.2f occupant-wait %d ticks", agent->bot_number,
			(uint32_t)agent->waypoint, (uint32_t)agent->route.count,
			origin.x, origin.y, origin.z, target.x, target.y, target.z,
			bot_nav_horizontal_distance(origin, target), bot_nav_abs(origin.z - target.z),
			agent->occupant_wait_ticks);
		return bot_nav_stuck(agent, resource, origin, patrol, "waypoint deadline");
	}

	polygon = agent->route.polygons[agent->waypoint];
	/* Never emit movement toward a waypoint through a vehicle or machine. A
	 * moving one blocks briefly; a persistent block replans.
	 * A tactical route's last waypoint is the target itself, within the goal's
	 * own polygon: the target's body is expected there, and physics still stops us. */
	if ((patrol || agent->waypoint + 1 < agent->route.count) &&
		!navigation_world_occupant_clear(&ignored_unit, origin, polygon, target, polygon))
	{
		agent->occupant_wait_ticks++;
		return BOT_NAVIGATION_WAITING;
	}
	if (agent->jump_waypoint != agent->waypoint &&
		navigation_world_jump_clear(unit_index, origin, target))
	{
		agent->jump_waypoint = agent->waypoint;
		agent->jump_active = TRUE;
		agent->jump_airborne = FALSE;
		agent->jump_tick = now;
		command->jump = TRUE;
		platform_log("bots: bot %d validated short jump to waypoint %u at (%.2f %.2f %.2f)",
			agent->bot_number, (uint32_t)agent->waypoint, target.x, target.y, target.z);
	}
	/* Map normalized planar route control into CE's world-yaw intent. This
	is input, not velocity; CE remains responsible for acceleration/physics. */
	command->has_move = bot_movement_direction(origin, target, &direction);
	command->yaw = arctangent(direction.y, direction.x);
	command->speed = PIN(speed, 0.f, 1.f);
	return BOT_NAVIGATION_MOVING;
}

/* Block the next polygon ahead, never the one underfoot: blocking that would
refuse this bot's own start segment on every replan. */
static enum bot_navigation_result bot_nav_stuck(
	struct bot_navigation_agent *agent,
	struct sn_resource const *resource,
	struct sn_point origin,
	boolean patrol,
	char const *reason)
{
	struct sn_point projected;
	uint32_t current_polygon;
	uint32_t polygon = SN_NONE;
	uint32_t index;

	if (sn_project(resource, bot_nav_ground(resource, origin), &current_polygon, &projected) != SN_FOUND)
		current_polygon = SN_NONE;
	/* (the corridor polygon after the one underfoot; off the corridor, the
	polygon the bot was walking into) */
	for (index = 0; index < agent->route.corridor_count; index++)
	{
		if (agent->route.corridor[index] == current_polygon)
			break;
	}
	if (index + 1 < agent->route.corridor_count)
		polygon = agent->route.corridor[index + 1];
	else if (index == agent->route.corridor_count && agent->waypoint < agent->route.count &&
		agent->route.polygons[agent->waypoint] != current_polygon)
		polygon = agent->route.polygons[agent->waypoint];
	if (polygon != SN_NONE)
		navigation_world_block(polygon);
	platform_log("bots: bot %d surface route blocked at polygon %d (standing on %d, %s); "
		"replanning", agent->bot_number, polygon == SN_NONE ? -1L : (int32_t)polygon,
		current_polygon == SN_NONE ? -1L : (int32_t)current_polygon, reason);
	bot_navigation_agent_reset_path(agent);
	if (patrol && agent->lane_assigned)
		agent->lane_phase = (short)(1 - agent->lane_phase);
	return BOT_NAVIGATION_FAILED;
}

#endif /* HALO_FEATURE_BOTS */
