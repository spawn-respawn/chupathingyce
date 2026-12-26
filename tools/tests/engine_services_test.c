#include "../../source/animation/quaternion_blend.h"
#include "../../port/linux/game/content_bytes.h"
#include "../../source/entities/handle.h"
#include "../../source/input/stick_axis.h"
#include "../../port/linux/src/voice_jitter.h"

#include <assert.h>

static void test_jitter(void)
{
	struct voice_jitter jitter;
	unsigned char sample = 42, output[VOICE_JITTER_PACKET_SIZE];
	int length;

	voice_jitter_reset(&jitter);
	assert(voice_jitter_put(&jitter, 10, UINT16_MAX, &sample, 1));
	assert(voice_jitter_put(&jitter, 11, 1, &sample, 1));
	assert(voice_jitter_take(&jitter, 69, output, &length) == _voice_jitter_wait);
	assert(voice_jitter_take(&jitter, 70, output, &length) == _voice_jitter_frame);
	assert(length == 1 && output[0] == sample);
	assert(voice_jitter_take(&jitter, 90, output, &length) == _voice_jitter_fec);
	assert(voice_jitter_take(&jitter, 110, output, &length) == _voice_jitter_frame);
	assert(voice_jitter_take(&jitter, 130, output, &length) == _voice_jitter_end);
}

int main(void)
{
	const unsigned char bytes[] = {0, 0x12, 0x34, 0x56, 0x78};
	const uint32_t handle = chupa_entity_handle(0x1234, 0xfffe);
	const struct chupa_quaternion identity = {0, 0, 0, 1};
	const struct chupa_quaternion opposite = {0, 0, 0, -1};
	const struct chupa_quaternion half_turn = {1, 0, 0, 0};
	struct chupa_quaternion q = chupa_quaternion_blend(identity, opposite, 0.5f);

	assert(q.x == 0.f && q.y == 0.f && q.z == 0.f && q.w == 1.f);
	q = chupa_quaternion_blend(identity, half_turn, 0.25f);
	assert(q.x == 0.25f && q.w == 0.75f);
	assert(handle == UINT32_C(0xfffe1234));
	assert(chupa_entity_slot(handle) == 0x1234 && chupa_entity_generation(handle) == 0xfffe);
	assert(content_u32le(bytes + 1) == UINT32_C(0x78563412));
	assert(content_u32be(bytes + 1) == UINT32_C(0x12345678));
	assert(content_u16le(bytes + 1) == 0x3412 && content_u16be(bytes + 1) == 0x1234);
	assert(chupa_stick_dead_zone(-1024, 1024) == 0);
	assert(chupa_stick_dead_zone(1024, 1024) == 0);
	assert(chupa_stick_dead_zone(2048, 1024) == 1057);
	assert(chupa_stick_dead_zone(-2048, 1024) == -1057);
	assert(chupa_stick_dead_zone(INT16_MIN, INT16_MAX) == INT16_MIN);
	assert(chupa_stick_dead_zone(INT16_MAX, 1024) == INT16_MAX);
	assert(chupa_stick_dead_zone(12, -1) == 12);
	test_jitter();
	return 0;
}
