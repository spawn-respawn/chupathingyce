#include "room_asset.h"

#include <ctype.h>
#include <string.h>

static int coordinate(const unsigned char **cursor, const unsigned char *end, float *out)
{
	const unsigned char *at = *cursor;
	unsigned value = 0;

	while (at != end && isspace(*at))
		++at;
	if (at == end || *at < '0' || *at > '9')
		return 0;
	while (at != end && *at >= '0' && *at <= '9')
	{
		value = value * 10u + (unsigned)(*at++ - '0');
		if (value > 800)
			return 0;
	}
	if (at != end && !isspace(*at))
		return 0;
	*cursor = at;
	*out = (float)value;
	return 1;
}

int room_geometry_decode(const void *encoded, size_t encoded_bytes, void *decoded, size_t decoded_bytes)
{
	struct room_geometry geometry;
	const unsigned char *at = encoded, *end;
	size_t index;

	if (!encoded || !decoded || !encoded_bytes || encoded_bytes > ROOM_ASSET_BYTES_MAX ||
		decoded_bytes != sizeof(geometry))
		return 0;
	end = at + encoded_bytes;
	for (index = 0; index < ROOM_WALL_COUNT; ++index)
	{
		struct chupa_box2 *wall = &geometry.walls[index];
		if (!coordinate(&at, end, &wall->left) || !coordinate(&at, end, &wall->top) ||
			!coordinate(&at, end, &wall->right) || !coordinate(&at, end, &wall->bottom) ||
			wall->left >= wall->right || wall->top >= wall->bottom)
			return 0;
	}
	while (at != end && isspace(*at))
		++at;
	if (at != end)
		return 0;
	memcpy(decoded, &geometry, sizeof(geometry));
	return 1;
}
