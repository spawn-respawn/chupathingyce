#pragma GCC visibility push(hidden)
#include "../../../engine/render/submission3.c"

/* The native host uses the shared C submission policy directly. The Blood
 * policy remains the differential reference and is reachable through the
 * exported descriptor below on toolchains that link Blood library roots. */
struct native_render_call {
    uint32_t op, status;
    uint64_t a[9];
    float f0, f1;
};
typedef char native_render_call_abi_assert[
    sizeof(struct native_render_call) == 88 ? 1 : -1];

struct host_sub_counts {
    uint64_t instance_count, primitive_count;
    uint16_t joints;
};
typedef char host_sub_counts_abi_assert[
    sizeof(struct host_sub_counts) == 24 ? 1 : -1];

struct host_sub_packet {
    uint32_t ok, pass;
    uint64_t primitive_index;
    uint64_t pose;
    int64_t program_index;
    float clip[16], relative[16];
    struct chupa_surface3 surface;
};
typedef char host_sub_packet_abi_assert[
    sizeof(struct host_sub_packet) == 360 ? 1 : -1];

struct host_sub_particle {
    uint32_t ok;
    uint64_t index;
    float v[12];
};
typedef char host_sub_particle_abi_assert[
    sizeof(struct host_sub_particle) == 64 ? 1 : -1];

static void fill_packet(struct host_sub_packet *out,
    const struct chupa_packet3 *p, const struct chupa_submission3 *r)
{
    memset(out, 0, sizeof(*out));
    out->ok = 1;
    out->pass = (uint32_t)p->pass;
    out->primitive_index = p->primitive ?
        (uint64_t)(p->primitive - r->primitives) : 0;
    out->pose = (uint64_t)(uintptr_t)p->pose;
    if (p->pass != CHUPA_PASS_SHADOW && p->program &&
        r->streams[CHUPA_PROGRAMS].data &&
        p->program >= r->streams[CHUPA_PROGRAMS].data &&
        p->program < r->streams[CHUPA_PROGRAMS].data +
            r->streams[CHUPA_PROGRAMS].count * CHUPA_PROGRAM_FLOATS)
    {
        out->program_index =
            (int64_t)((p->program - r->streams[CHUPA_PROGRAMS].data) /
                CHUPA_PROGRAM_FLOATS) + 1;
    }
    memcpy(out->clip, p->clip, sizeof(out->clip));
    memcpy(out->relative, p->relative, sizeof(out->relative));
    out->surface = p->surface;
}

static uint32_t host_policy_validate(const struct native_render_call *call)
{
    const struct chupa_scene3 *scene =
        (const struct chupa_scene3 *)(uintptr_t)call->a[0];
    const struct chupa_skin_stream *skin =
        (const struct chupa_skin_stream *)(uintptr_t)call->a[1];
    bool has_skin = call->a[2] != 0;
    struct host_sub_counts *counts =
        (struct host_sub_counts *)(uintptr_t)call->a[3];
    if (!scene || !counts || call->a[4] != 1 || !valid_scene(scene) ||
        !valid_skin(has_skin ? skin : NULL, scene->mesh.count))
        return 0;
    for (size_t k = 0; k < CHUPA_STREAM_COUNT; k++)
        if (scene->streams[k].count > chupa_stream_limit[k])
            return 0;
    counts->instance_count = scene->instance_count;
    counts->primitive_count = scene->primitive_count;
    counts->joints = has_skin ? skin->joint_count : 0;
    return 1;
}

static uint32_t host_policy_populate(const struct native_render_call *call)
{
    const struct chupa_scene3 *scene =
        (const struct chupa_scene3 *)(uintptr_t)call->a[0];
    const struct chupa_skin_stream *skin =
        (const struct chupa_skin_stream *)(uintptr_t)call->a[1];
    bool has_skin = call->a[2] != 0;
    struct chupa_submission3 *r =
        (struct chupa_submission3 *)(uintptr_t)call->a[3];
    struct chupa_instance3 *instances =
        (struct chupa_instance3 *)(uintptr_t)call->a[5];
    struct chupa_primitive3 *primitives =
        (struct chupa_primitive3 *)(uintptr_t)call->a[7];
    if (!scene || !r || call->a[4] != 1 || !valid_scene(scene) ||
        !valid_skin(has_skin ? skin : NULL, scene->mesh.count) ||
        (scene->instance_count && (!instances ||
            call->a[6] < scene->instance_count)) ||
        (scene->primitive_count && (!primitives ||
            call->a[8] < scene->primitive_count)))
        return 0;
    for (size_t k = 0; k < CHUPA_STREAM_COUNT; k++)
    {
        const struct chupa_stream_data3 *stream = &scene->streams[k];
        if (!stream->count) continue;
        if (!stream->data || stream->count > chupa_stream_limit[k] ||
            !r->streams[k].data)
            return 0;
    }
    if (scene->instance_count)
        memcpy(instances, scene->instances,
            scene->instance_count * sizeof(*instances));
    if (scene->primitive_count)
        memcpy(primitives, scene->primitives,
            scene->primitive_count * sizeof(*primitives));
    for (size_t k = 0; k < CHUPA_STREAM_COUNT; k++)
    {
        const struct chupa_stream_data3 *stream = &scene->streams[k];
        if (!stream->count) continue;
        size_t bytes = stream->count * chupa_stream_width[k] * sizeof(float);
        memcpy(r->streams[k].data, stream->data, bytes);
        r->streams[k].count = stream->count;
    }
    r->instances = instances;
    r->primitives = primitives;
    r->instance_count = scene->instance_count;
    r->primitive_count = scene->primitive_count;
    r->joints = has_skin ? skin->joint_count : 0;
    r->lastTime = 0;
    r->zoneSet = false;
    memset(&r->bounds, 0, sizeof(r->bounds));
    bool first = true;
    for (size_t i = 0; i < scene->instance_count; i++)
    {
        const struct chupa_instance3 *instance = &scene->instances[i];
        const struct chupa_primitive3 *p =
            &scene->primitives[instance->primitive];
        if (p->material.surface.sky) continue;
        struct chupa_bounds3 box =
            chupa_world_bounds(p->bounds, instance->world);
        for (int j = 0; j < 3; j++)
        {
            if (first || box.min[j] < r->bounds.min[j])
                r->bounds.min[j] = box.min[j];
            if (first || box.max[j] > r->bounds.max[j])
                r->bounds.max[j] = box.max[j];
        }
        first = false;
    }
    r->clear[0] = .08f;
    r->clear[1] = .12f;
    r->clear[2] = .19f;
    for (size_t i = 0; i < scene->primitive_count; i++)
    {
        const float *fog = scene->primitives[i].material.surface.fog;
        if (fog[5] > 0)
        {
            memcpy(r->clear, fog, sizeof(r->clear));
            break;
        }
    }
    return 1;
}

static uint32_t host_policy_frame_begin(const struct native_render_call *call)
{
    struct chupa_frame3 *frame =
        (struct chupa_frame3 *)(uintptr_t)call->a[1];
    struct chupa_submission3 *r =
        (struct chupa_submission3 *)(uintptr_t)call->a[0];
    const struct chupa_camera3 *camera =
        (const struct chupa_camera3 *)(uintptr_t)call->a[3];
    const struct chupa_draw_pose *poses =
        (const struct chupa_draw_pose *)(uintptr_t)call->a[4];
    if (!frame || !r || !camera || call->a[2] != 1) return 0;
    return chupa_frame3_begin(frame, r, *camera, call->f0, call->f1,
        poses, (size_t)call->a[5]) ? 1 : 0;
}

static uint32_t host_policy_shadow(const struct native_render_call *call)
{
    struct chupa_frame3 *frame =
        (struct chupa_frame3 *)(uintptr_t)call->a[0];
    struct host_sub_packet *out =
        (struct host_sub_packet *)(uintptr_t)call->a[2];
    if (!frame || !out || call->a[1] != 1 || call->a[3] != 1) return 0;
    struct chupa_packet3 packet;
    if (!chupa_frame3_shadow(frame, &packet)) return 0;
    fill_packet(out, &packet, frame->scene);
    return 1;
}

static uint32_t host_policy_color(const struct native_render_call *call)
{
    struct chupa_frame3 *frame =
        (struct chupa_frame3 *)(uintptr_t)call->a[0];
    struct host_sub_packet *out =
        (struct host_sub_packet *)(uintptr_t)call->a[2];
    if (!frame || !out || call->a[1] != 1 || call->a[3] != 1) return 0;
    struct chupa_packet3 packet;
    if (!chupa_frame3_color(frame, &packet)) return 0;
    fill_packet(out, &packet, frame->scene);
    return 1;
}

static uint32_t host_policy_particle(const struct native_render_call *call)
{
    struct chupa_frame3 *frame =
        (struct chupa_frame3 *)(uintptr_t)call->a[0];
    struct host_sub_particle *out =
        (struct host_sub_particle *)(uintptr_t)call->a[2];
    if (!frame || !out || call->a[1] != 1 || call->a[3] != 1) return 0;
    float v[12];
    size_t index = 0;
    if (!chupa_frame3_particle(frame, v, &index)) return 0;
    memset(out, 0, sizeof(*out));
    out->ok = 1;
    out->index = (uint64_t)index;
    memcpy(out->v, v, sizeof(v));
    return 1;
}

__attribute__((visibility("default"), weak, used))
uint32_t chupa_host_render_policy(uint64_t call_addr)
{
    const struct native_render_call *call =
        (const struct native_render_call *)(uintptr_t)call_addr;
    if (!call) return 0;
    switch (call->op)
    {
    case 0: return host_policy_validate(call);
    case 1: return host_policy_populate(call);
    case 2: return host_policy_frame_begin(call);
    case 3: return host_policy_shadow(call);
    case 4: return host_policy_color(call);
    case 5: return host_policy_particle(call);
    default: return 0;
    }
}


void chupa_host_submission_set_particles(void *opaque, const float *sprites,
    size_t count)
{
    struct chupa_submission3 *r = (struct chupa_submission3 *)opaque;
    static struct chupa_submission3 *last_renderer;
    static const void *last_marker;
    static float *weather;
    static size_t weather_count;
    if (!r) return;
    if (last_renderer != r || last_marker != (const void *)r->instances)
    {
        free(weather);
        weather = NULL;
        weather_count = 0;
        last_renderer = r;
        last_marker = (const void *)r->instances;
        struct chupa_stream_data3 initial = r->streams[CHUPA_PARTICLES];
        if (initial.data && initial.count)
        {
            weather_count = (size_t)initial.count;
            if (weather_count > chupa_stream_limit[CHUPA_PARTICLES])
                weather_count = chupa_stream_limit[CHUPA_PARTICLES];
            weather = (float *)malloc(weather_count *
                chupa_stream_width[CHUPA_PARTICLES] * sizeof(float));
            if (!weather) weather_count = 0;
            else memcpy(weather, initial.data, weather_count *
                chupa_stream_width[CHUPA_PARTICLES] * sizeof(float));
        }
    }
    size_t total = weather_count + count;
    if (total > chupa_stream_limit[CHUPA_PARTICLES])
        total = chupa_stream_limit[CHUPA_PARTICLES];
    size_t floats = chupa_stream_width[CHUPA_PARTICLES];
    float *buffer = total ? (float *)malloc(total * floats * sizeof(float)) : NULL;
    if (total && !buffer) return;
    if (weather_count)
    {
        size_t keep = weather_count < total ? weather_count : total;
        memcpy(buffer, weather, keep * floats * sizeof(float));
    }
    if (count)
    {
        size_t keep = count;
        if (weather_count + keep > total) keep = total > weather_count ?
            total - weather_count : 0;
        if (keep) memcpy(buffer + weather_count * floats, sprites,
            keep * floats * sizeof(float));
    }
    free(r->streams[CHUPA_PARTICLES].data);
    r->streams[CHUPA_PARTICLES].data = buffer;
    r->streams[CHUPA_PARTICLES].count = total;
}
