#ifndef CHUPA_GLB_INTERNAL_H
#define CHUPA_GLB_INTERNAL_H

#include "glb.h"
#include "vendor/cgltf/cgltf.h"

/* +Y up, +Z towards viewer -> +Z up, -X towards viewer. */
static const struct chupa_matrix4 glb_basis = {{0,1,0,0, 0,0,1,0, -1,0,0,0, 0,0,0,1}};
const char *chupa_glb_import_motion(const cgltf_data *data, const cgltf_node *const *nodes,
	const struct chupa_scene3 *scene, struct chupa_glb_motion *motion);

/* Blood-owned GLB scene/motion arenas are released through these exports. */
void chupa_blood_glb_free_scene(struct chupa_scene3 *scene, size_t count);
void chupa_blood_glb_free_motion(struct chupa_glb_motion *motion, size_t count);

#endif
