#ifndef CHUPA_RENDER_RENDERER3_H
#define CHUPA_RENDER_RENDERER3_H

#include "scene3.h"

struct chupa_host;
struct chupa_renderer3;
struct chupa_texture3 { const uint8_t *rgba; uint32_t width, height; };

/* Copies a two-sided triangle list and tightly packed RGBA8 texture at creation.
 * Close before destroying the host. Readback mode allows synchronous pixel tests. */
struct chupa_renderer3 *chupa_renderer3_open(struct chupa_host *host, const struct chupa_mesh3 *mesh,
	struct chupa_texture3 texture, bool readback);
enum { CHUPA_PROBE_WIDTH = 64 };
/* Optional probe receives the central horizontal strip in BGRA8 byte order. */
bool chupa_renderer3_draw(struct chupa_renderer3 *renderer, struct chupa_camera3 camera,
	uint8_t *probe);
void chupa_renderer3_close(struct chupa_renderer3 *renderer);

#endif
