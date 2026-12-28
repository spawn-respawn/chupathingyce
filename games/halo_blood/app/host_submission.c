#pragma GCC visibility push(hidden)
#define CHUPA_BLOOD_RENDER 1
#define chupa_blood_render_submission_validate native_submission_validate
#define chupa_blood_render_submission_populate native_submission_populate
#define chupa_blood_render_frame_begin native_frame_begin
#define chupa_blood_render_frame_shadow native_frame_shadow
#define chupa_blood_render_frame_color native_frame_color
#define chupa_blood_render_frame_particle native_frame_particle
#include "../../../engine/render/submission3.c"
#undef chupa_blood_render_submission_validate
#undef chupa_blood_render_submission_populate
#undef chupa_blood_render_frame_begin
#undef chupa_blood_render_frame_shadow
#undef chupa_blood_render_frame_color
#undef chupa_blood_render_frame_particle

/* Single exported host bridge into the Blood submission policy. Hidden C
 * wrappers below only marshal the Metal backend's calls into this descriptor. */
struct native_render_call {
    uint32_t op, status;
    uint64_t a[9];
    float f0, f1;
};
static_assert(sizeof(struct native_render_call) == 88, "render call ABI");

extern uint32_t chupa_host_render_policy(uint64_t call_addr);

static bool call_policy(struct native_render_call *call)
{
    call->status = chupa_host_render_policy((uint64_t)(uintptr_t)call);
    return call->status != 0;
}

static uint64_t ptr(const void *value)
{
    return (uint64_t)(uintptr_t)value;
}

bool native_submission_validate(const void *scene, const void *skin,
    size_t has_skin, struct chupa_blood_sub_counts *counts, size_t counts_len)
{
    struct native_render_call call = {.op = 0, .a = {
        ptr(scene), ptr(skin), (uint64_t)has_skin, ptr(counts), (uint64_t)counts_len}};
    return call_policy(&call);
}

bool native_submission_populate(const void *scene, const void *skin,
    size_t has_skin, void *submission, size_t submission_len,
    void *instances, size_t instances_len, void *primitives, size_t primitives_len)
{
    struct native_render_call call = {.op = 1, .a = {
        ptr(scene), ptr(skin), (uint64_t)has_skin, ptr(submission),
        (uint64_t)submission_len, ptr(instances), (uint64_t)instances_len,
        ptr(primitives), (uint64_t)primitives_len}};
    return call_policy(&call);
}

bool native_frame_begin(uint64_t scene_addr, void *frame, size_t frame_len,
    const void *camera, float aspect, float elapsed, uint64_t poses_addr,
    uint64_t pose_count)
{
    struct native_render_call call = {.op = 2, .a = {
        scene_addr, ptr(frame), (uint64_t)frame_len, ptr(camera), poses_addr,
        pose_count}, .f0 = aspect, .f1 = elapsed};
    return call_policy(&call);
}

bool native_frame_shadow(void *frame, size_t frame_len,
    struct chupa_blood_sub_packet *packet, size_t packet_len)
{
    struct native_render_call call = {.op = 3, .a = {
        ptr(frame), (uint64_t)frame_len, ptr(packet), (uint64_t)packet_len}};
    return call_policy(&call);
}

bool native_frame_color(void *frame, size_t frame_len,
    struct chupa_blood_sub_packet *packet, size_t packet_len)
{
    struct native_render_call call = {.op = 4, .a = {
        ptr(frame), (uint64_t)frame_len, ptr(packet), (uint64_t)packet_len}};
    return call_policy(&call);
}

struct chupa_blood_sub_particle native_frame_particle(void *frame,
    size_t frame_len)
{
    struct chupa_blood_sub_particle result = {0};
    struct native_render_call call = {.op = 5, .a = {
        ptr(frame), (uint64_t)frame_len, ptr(&result), 1}};
    if (!call_policy(&call)) return (struct chupa_blood_sub_particle){0};
    return result;
}
