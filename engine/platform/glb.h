#ifndef CHUPA_GLB_H
#define CHUPA_GLB_H

#include "../render/static_scene.h"

/* Optional host adapter for static, self-contained glTF 2 binary scenes.
 * On success the caller owns out; on failure out is empty and the returned
 * string is a static error description. Pass an empty output. */
const char *chupa_glb_load(const char *path, struct chupa_scene3 *out);
void chupa_glb_free(struct chupa_scene3 *scene);

#endif
